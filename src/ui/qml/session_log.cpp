// Koma-San — the session log implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "session_log.h"

#include "diag_phase.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QByteArray>
#include <QList>
#include <QStandardPaths>
#include <QTextStream>
#include <QtGlobal>

#include <exception>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>

#if defined(__linux__) || defined(__ANDROID__) || defined(__APPLE__)
#    include <fcntl.h>
#    include <unistd.h>
#    define KOMA_HAVE_SIGNALS 1
#    if defined(__ANDROID__)
// Android's bionic ships <execinfo.h> but does not declare the backtrace
// functions for every API level (they are missing at 28, where this application
// starts), so the frame walk comes from the C++ unwinder instead - which every
// C++ binary links, and which needs no symbolisation to be useful: the addresses
// plus the signal name locate the crash in the release's debug symbols.
#        include <stdint.h>
#        include <unwind.h>
#        define KOMA_HAVE_UNWIND 1
#    elif defined(__has_include)
#        if __has_include(<execinfo.h>)
#            include <execinfo.h>
#            define KOMA_HAVE_BACKTRACE 1
#        endif
#    endif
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

#ifdef KOMA_HAVE_UNWIND

//! One frame address per line, as hex, written straight to the log. Built by hand
//! rather than with snprintf: this runs inside a signal handler, where the only
//! things that may be called are the ones that cannot allocate, lock or fault again.
struct UnwindState {
    int depth = 0;
};

_Unwind_Reason_Code writeFrame(struct _Unwind_Context* context, void* argument) {
    auto* state = static_cast<UnwindState*>(argument);
    if (state == nullptr || state->depth >= 40) return _URC_END_OF_STACK;
    const uintptr_t pc = static_cast<uintptr_t>(_Unwind_GetIP(context));
    if (pc == 0) return _URC_END_OF_STACK;
    ++state->depth;
    char text[2 + sizeof(uintptr_t) * 2 + 1];
    int length = 0;
    text[length++] = '0';
    text[length++] = 'x';
    bool started = false;
    for (int shift = static_cast<int>(sizeof(uintptr_t) * 8) - 4; shift >= 0; shift -= 4) {
        const unsigned nibble = static_cast<unsigned>((pc >> shift) & 0xFu);
        if (nibble == 0 && !started && shift > 0) continue;
        started = true;
        text[length++] = static_cast<char>(nibble < 10u ? '0' + nibble : 'a' + (nibble - 10u));
    }
    text[length++] = '\n';
    writeRaw(text, length);
    return _URC_NO_REASON;
}

#endif  // KOMA_HAVE_UNWIND

void writeStallLine(long long staleMs, const char* gui, const char* render) {
    char line[360];
    int length = 0;
    for (const char* c = "stall "; *c && length < 320; ++c) line[length++] = *c;
    length = appendNumber(line, length, staleMs);
    const char* parts[2][2] = {{" gui=", gui}, {" render=", render}};
    for (const auto& part : parts) {
        for (const char* c = part[0]; *c && length < 340; ++c) line[length++] = *c;
        for (const char* c = part[1]; c != nullptr && *c && length < 350; ++c) line[length++] = *c;
    }
    line[length++] = '\n';
    writeRaw(line, length);
}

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
#elif defined(KOMA_HAVE_UNWIND)
    {
        UnwindState state;
        _Unwind_Backtrace(writeFrame, &state);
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

//! Append a decimal number. Hand-rolled because these lines are written from a
//! signal handler and from the watchdog thread, neither of which may allocate.
int appendNumber(char* out, int length, long long value) {
    char digits[24];
    int count = 0;
    const bool negative = value < 0;
    if (negative) value = -value;
    do {
        digits[count++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value > 0 && count < 23);
    if (negative) out[length++] = '-';
    while (count > 0) out[length++] = digits[--count];
    return length;
}

void writeWatchLine(const char* tag, long long first, const char* text) {
    char line[320];
    int length = 0;
    for (const char* c = tag; *c && length < 300; ++c) line[length++] = *c;
    line[length++] = ' ';
    length = appendNumber(line, length, first);
    if (text != nullptr && *text != '\0') {
        line[length++] = ' ';
        for (const char* c = text; *c && length < 300; ++c) line[length++] = *c;
    }
    line[length++] = '\n';
    writeRaw(line, length);
}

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
            qint64 lastStallMs = 0;
            QString lastStallPhase;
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
                } else if (tag == QLatin1String("stall")) {
                    // "stall <ms since the last beat> <what>": the watchdog thread
                    // was alive while the window was not. A freeze, not a death.
                    lastStallMs = line.section(' ', 1, 1).toLongLong();
                    lastStallPhase = line.section(' ', 2);  // "gui=... render=..."
                } else if (tag == QLatin1String("resumed")) {
                    lastStallMs = 0;  // it came back: the previous stall is history
                    lastStallPhase.clear();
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
                    // If the watchdog saw it, say how long the window was dead: a
                    // 3-second stall under a pinch and a 30-second stall are
                    // different defects.
                    const QString frozen =
                        lastStallMs > 0
                            ? QStringLiteral(" (the window was unresponsive for %1 ms%2)")
                                  .arg(lastStallMs)
                                  .arg(lastStallPhase.isEmpty()
                                           ? QString()
                                           : QStringLiteral(", in %1").arg(lastStallPhase))
                            : QString();
                    m_lastStall = QStringLiteral("The last session stopped responding at %1 while: %2%3%4")
                                      .arg(when, doing, build, frozen);
                } else {
                    m_lastStall = QStringLiteral("The last session ended suddenly at %1 while: %2%3")
                                      .arg(when, doing, build);
                }
            }
        }
    }
    openForWriting();
    recordModules();

    // --- the watchdog ------------------------------------------------------
    //
    // The beat is written by the GUI thread every half second; a thread that is not
    // the GUI thread watches it. If the window stops answering while the process is
    // still alive, that is a *freeze* - a different defect, with a different cause,
    // from a crash - and from the outside it used to look identical: "ended
    // suddenly", with no way to tell whether the process died or merely stopped.
    m_lastBeatMs.store(m_startedMs, std::memory_order_relaxed);
    m_watch = std::thread([this]() {
        qint64 stalledSince = 0;
        while (!m_watchStop.load(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            const qint64 now = nowMs();
            const qint64 last = m_lastBeatMs.load(std::memory_order_relaxed);
            if (last <= 0) continue;
            const qint64 stale = now - last;
            // No note text here on purpose: `m_current` belongs to the GUI thread,
            // and reading a QString while that thread writes it is a race. The phase
            // is already in the log, written by the thread that was there.
            if (stale > 2500 && stalledSince == 0) {
                stalledSince = now;
                // The names are the whole point: which phase was the GUI thread in,
                // and which phase was the render thread in, when the window stopped
                // answering.
                writeStallLine(stale, diag::gui(), diag::render());
            } else if (stale < 1200 && stalledSince != 0) {
                writeWatchLine("resumed", now - stalledSince, nullptr);
                stalledSince = 0;
            }
        }
    });
}

SessionLog::~SessionLog() {
    m_watchStop.store(true, std::memory_order_relaxed);
    if (m_watch.joinable()) m_watch.join();
    if (m_file.isOpen()) write(QStringLiteral("quit %1").arg(nowMs()), true);
}

void SessionLog::recordModules() {
    QFile maps(QStringLiteral("/proc/self/maps"));
    if (!maps.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    const QStringList lines = QString::fromUtf8(maps.readAll()).split('\n');
    maps.close();
    QStringList seen;
    for (const QString& line : lines) {
        // address range, permissions, offset, device, inode, path
        const QStringList field = line.split(' ', Qt::SkipEmptyParts);
        if (field.size() < 6) continue;
        if (!field.at(1).contains(QLatin1Char('x'))) continue;  // executable mappings only
        const QString path = field.mid(5).join(QLatin1Char(' '));
        if (!path.contains(QLatin1String(".so"))) continue;
        const QString start = field.at(0).section(QLatin1Char('-'), 0, 0);
        const QString entry = start + QLatin1Char(' ') + path;
        if (seen.contains(entry)) continue;
        seen.append(entry);
        write(QStringLiteral("map %1").arg(entry), false);
    }
}

QString SessionLog::reportText() const {
    // Everything a person needs to send, in one string, in the order it is useful.
    QString head = QStringLiteral("build %1\nmemory %2 MB\nlog %3\n")
                       .arg(buildId())
                       .arg(memoryMb())
                       .arg(m_path);
    QStringList lines;
    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (line.isEmpty()) continue;
            lines.append(line);
            // Two sessions' worth: enough to hold the module table written at the
            // start of the session that died together with the lines it died on.
            if (lines.size() > 400) lines.removeFirst();
        }
        file.close();
    }
    if (lines.isEmpty()) return head + QStringLiteral("(nothing was written)\n");
    return head + QStringLiteral("---\n") + lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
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
    m_lastBeatMs.store(nowMs(), std::memory_order_relaxed);
    // Throttled: the file is small on purpose, and the trickle must not cost frames.
    if (nowMs() - m_lastWriteMs < 900) return;
    write(QStringLiteral("beat %1").arg(nowMs()), false);
}

int SessionLog::memoryMb() const {
    QFile statm(QStringLiteral("/proc/self/statm"));
    if (!statm.open(QIODevice::ReadOnly | QIODevice::Text)) return -1;
    const QList<QByteArray> parts = statm.readAll().trimmed().split(' ');
    statm.close();
    if (parts.size() < 2) return -1;
    bool ok = false;
    const qint64 pages = parts.at(1).toLongLong(&ok);  // field 2: resident pages
    if (!ok || pages <= 0) return -1;
    // 4 KiB pages: true on every ABI this ships for.
    return static_cast<int>(pages * 4096 / (1024 * 1024));
}

void SessionLog::clearReport() {
    if (m_lastStall.isEmpty()) return;
    m_lastStall.clear();
    emit lastStallChanged();
}

}  // namespace koma::ui
