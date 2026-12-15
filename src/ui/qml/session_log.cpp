// Koma-San — the session log implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "session_log.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>

namespace koma::ui {
namespace {

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

//! How long the event loop may be silent before the silence is called a freeze. A beat
//! is written every half second; four missed beats is a stall, not a slow frame.
constexpr qint64 kStallMs = 2100;

}  // namespace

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
            while (!in.atEnd()) {
                const QString line = in.readLine();
                if (line.isEmpty()) continue;
                const QString tag = line.section(' ', 0, 0);
                lastTag = tag;
                if (tag == QLatin1String("note")) {
                    lastNote = line.section(' ', 2).trimmed();
                } else if (tag == QLatin1String("beat")) {
                    lastBeat = line.section(' ', 1, 1).toLongLong();
                }
            }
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
                if (silence >= kStallMs) {
                    m_lastStall = QStringLiteral("The last session stopped responding at %1 while: %2")
                                      .arg(when, doing);
                } else {
                    m_lastStall = QStringLiteral("The last session ended suddenly at %1 while: %2")
                                      .arg(when, doing);
                }
            }
        }
    }
    openForWriting();
}

SessionLog::~SessionLog() {
    if (m_file.isOpen()) write(QStringLiteral("quit %1").arg(nowMs()), true);
}

void SessionLog::openForWriting() {
    m_file.setFileName(m_path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return;
    m_startedMs = nowMs();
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
