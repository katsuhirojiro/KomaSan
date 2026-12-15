// Koma-San — the session log implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "session_log.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>
#include <QtGlobal>

#include <exception>

#include <csignal>
#include <cstdlib>

#if defined(__linux__) || defined(__ANDROID__) || defined(__APPLE__)
#    include <fcntl.h>
#    include <unistd.h>
#    if defined(__has_include)
#        if __has_include(<execinfo.h>)
#            include <execinfo.h>
#            define KOMA_HAVE_BACKTRACE 1
#        endif
#    endif
#    define KOMA_HAVE_SIGNALS 1
#endif

namespace koma::ui {
namespace {

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

//! How long the event loop may be silent before the silence is called a freeze. A beat
//! is written every half second; four missed beats is a stall, not a slow frame.
constexpr qint64 kStallMs = 2100;

//! The commit and the compile time of this package. The commit alone is not enough:
//! the same commit rebuilt is a different binary, and "which build died" is the first
//! question a report has to answer.
QString buildIdentity() {
#ifdef KOMA_BUILD_ID
    return QStringLiteral(KOMA_BUILD_ID) + QStringLiteral(" ") +
           QStringLiteral(__DATE__) + QStringLiteral(" ") + QStringLiteral(__TIME__);
#else
    return QStringLiteral("local ") + QStringLiteral(__DATE__) + QStringLiteral(" ") +
           QStringLiteral(__TIME__);
#endif
}

// --- the fatal path -------------------------------------------------------
//
// Signal-safe by construction: a pre-opened descriptor, `write`, and nothing that
// allocates, locks or talks to Qt.
int g_faultFd = -1;

#ifdef KOMA_HAVE_SIGNALS
volatile std::sig_atomic_t g_inFault = 0;

const char* signalName(int sig) {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV";
        case SIGBUS: return "SIGBUS";
        case SIGFPE: return "SIGFPE";
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
        default: return "SIG?";
    }
}

#endif  // KOMA_HAVE_SIGNALS

void writeRaw(const char* text, int length) {
    if (g_faultFd < 0 || length <= 0) return;
#ifdef KOMA_HAVE_SIGNALS
    ssize_t written = 0;
    while (written < length) {
        const ssize_t n = ::write(g_faultFd, text + written, static_cast<size_t>(length - written));
        if (n <= 0) break;
        written += n;
    }
#else
    Q_UNUSED(text);
#endif
}

#ifdef KOMA_HAVE_SIGNALS

void faultHandler(int sig) {
    if (g_inFault) std::_Exit(128 + sig);  // the handler faulted: stop recursing
    g_inFault = 1;
    const char* name = signalName(sig);
    char line[96];
    // "fatal <sig> <name>\n"
    int length = 0;
    const char* prefix = "fatal ";
    while (*prefix) line[length++] = *prefix++;
    char digits[8];
    int count = 0;
    int value = sig;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value > 0 && count < 7);
    while (count > 0) line[length++] = digits[--count];
    line[length++] = ' ';
    for (const char* c = name; *c && length < 90; ++c) line[length++] = *c;
    line[length++] = '\n';
    writeRaw(line, length);
#ifdef KOMA_HAVE_BACKTRACE
    {
        void* frames[48];
        const int n = backtrace(frames, 48);
        if (n > 0) backtrace_symbols_fd(frames, n, g_faultFd);
    }
#endif
    ::signal(sig, SIG_DFL);
    ::raise(sig);
}

void terminateHandler() {
    static const char line[] = "fatal 0 terminate\n";
    writeRaw(line, static_cast<int>(sizeof(line) - 1));
    std::abort();  // SIGABRT, which the signal handler reports (with a backtrace)
}

#endif  // KOMA_HAVE_SIGNALS

//! Qt's own warnings, copied into the log. A Qt critical immediately before a death is
//! usually the reason ("QPainter::begin: ..."), and it went to logcat, which nobody on
//! the tablet can read.
QtMessageHandler g_previousHandler = nullptr;
int g_messageLimit = 400;

void qtMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    if (g_previousHandler) g_previousHandler(type, context, message);
    if (g_faultFd < 0) return;
    if (type != QtWarningMsg && type != QtCriticalMsg && type != QtFatalMsg) return;
    if (g_messageLimit-- <= 0) return;
    const QByteArray utf8 = message.toUtf8();
    const char* level = type == QtFatalMsg ? "fatal" : (type == QtCriticalMsg ? "critical" : "warning");
    char prefix[16];
    int length = 0;
    const char* marker = "msg ";
    while (*marker) prefix[length++] = *marker++;
    for (const char* c = level; *c; ++c) prefix[length++] = *c;
    prefix[length++] = ' ';
    writeRaw(prefix, length);
    writeRaw(utf8.constData(), utf8.size());
    writeRaw("\n", 1);
}

}  // namespace

QString SessionLog::buildId() const { return buildIdentity(); }

SessionLog::SessionLog(QObject* parent) : QObject(parent) {
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty()) directory = QDir::tempPath() + QStringLiteral("/koma-san");
    QDir().mkpath(directory);
    m_path = directory + QStringLiteral("/session.log");

    // --- what the previous session was doing when it stopped ----------------
    {
        QFile previous(m_path);
        if (previous.exists() && previous.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&previous);
            QString lastNote;
            qint64 lastBeat = 0;
            QString lastTag;
            QString lastBuild;
            QString lastFatal;
            while (!in.atEnd()) {
                const QString line = in.readLine();
                if (line.isEmpty()) continue;
                const QString tag = line.section(' ', 0, 0);
                lastTag = tag;
                if (tag == QLatin1String("note")) {
                    lastNote = line.section(' ', 2).trimmed();
                } else if (tag == QLatin1String("beat")) {
                    lastBeat = line.section(' ', 1, 1).toLongLong();
                } else if (tag == QLatin1String("build")) {
                    lastBuild = line.section(' ', 1).trimmed();
                } else if (tag == QLatin1String("fatal")) {
                    // "fatal <signal> <what>": the handler got there before the
                    // process died, so the report can say what killed it instead of
                    // guessing from the last note.
                    lastFatal = line.section(' ', 1).trimmed();
                }
            }
            m_lastBuild = lastBuild;
            m_lastFatal = lastFatal;
            // A clean exit says so. Anything else means the process went away: the
            // question is only whether it went away *after* it had stopped responding.
            if (!lastTag.isEmpty() && lastTag != QLatin1String("quit")) {
                const qint64 endedMs = QFileInfo(m_path).lastModified().toMSecsSinceEpoch();
                const qint64 silence = lastBeat > 0 ? endedMs - lastBeat : kStallMs;
                const QString when = QDateTime::fromMSecsSinceEpoch(endedMs)
                                         .toString(QStringLiteral("HH:mm"));
                const QString doing = lastNote.isEmpty()
                                          ? QStringLiteral("starting up")
                                          : lastNote;
                // The build comes last and in brackets: a report that names a build
                // can be checked against the package that was installed.
                const QString build = m_lastBuild.isEmpty()
                                          ? QString()
                                          : QStringLiteral(" [build %1]").arg(m_lastBuild);
                if (!m_lastFatal.isEmpty()) {
                    m_lastStall = QStringLiteral("The last session crashed at %1 (%2) while: %3%4")
                                      .arg(when, m_lastFatal, doing, build);
                } else if (silence >= kStallMs) {
                    m_lastStall = QStringLiteral("The last session stopped responding at %1 while: %2%3")
                                      .arg(when, doing, build);
                } else {
                    m_lastStall = QStringLiteral("The last session ended suddenly at %1 while: %2%3")
                                      .arg(when, doing, build);
                }
            }
        }
    }
    openForWriting();
}

SessionLog::~SessionLog() {
    if (m_file.isOpen()) write(QStringLiteral("quit %1").arg(nowMs()), true);
}

void SessionLog::installCrashHandler(const QString& path) {
#ifdef KOMA_HAVE_SIGNALS
    // Opened before any of it can fail: the handler may not allocate, open a file or
    // ask Qt where the log lives, because it runs while the heap is in an unknown
    // state.
    g_faultFd = ::open(path.toUtf8().constData(), O_WRONLY | O_APPEND | O_CREAT, 0600);
    if (g_faultFd < 0) return;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) ::signal(sig, faultHandler);
    std::set_terminate(terminateHandler);
#endif
    g_previousHandler = qInstallMessageHandler(qtMessageHandler);
}

void SessionLog::openForWriting() {
    m_file.setFileName(m_path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return;
    m_startedMs = nowMs();
    // First line, always: which build is running. A report about "the app" is worth
    // nothing when three packages have gone to the same tablet.
    write(QStringLiteral("build %1").arg(buildIdentity()), true);
    write(QStringLiteral("start %1").arg(m_startedMs), true);
}

void SessionLog::write(const QString& line, bool force) {
    Q_UNUSED(force);
    if (!m_file.isOpen()) return;
    QTextStream out(&m_file);
    out << line << '\n';
    out.flush();
    m_file.flush();
    m_lastWriteMs = nowMs();
}

void SessionLog::note(const QString& what) {
    m_current = what;
    write(QStringLiteral("note %1 %2").arg(nowMs()).arg(what), true);
}

void SessionLog::beat() {
    // Throttled: the file is small on purpose, and the trickle must not cost frames.
    if (nowMs() - m_lastWriteMs < 900) return;
    write(QStringLiteral("beat %1").arg(nowMs()), false);
}

void SessionLog::clearReport() {
    if (m_lastStall.isEmpty()) return;
    m_lastStall.clear();
    emit lastStallChanged();
}

}  // namespace koma::ui
