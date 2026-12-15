// Koma-San — the session log: what the application was doing when it stopped.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Why this exists: two builds went to a tablet and came back as "it froze", and a
// freeze leaves nothing behind — no crash report, no log the artist can reach without
// a cable and adb. So the application now writes four words at a time to a file it owns,
// and the next launch reads them.
//
// The file is a flat list of lines:
//
//     build <commit> <build time>     (which package wrote this file)
//     start <epochMs>
//     note  <epochMs> <what the application was doing>
//     beat  <epochMs>                 (every half second, while the event loop turns)
//     fatal <signal> <what died>      (a crash handler got there first)
//     msg   <level> <text>            (a Qt warning/critical/fatal message)
//     quit  <epochMs>                 (only on a clean exit)
//
// A session whose last line is not `quit` did not end: it was killed, or it stopped
// responding. If the last beat is more than a few seconds before the file's own
// timestamp, the event loop had stopped turning — a freeze — and the report names the
// last note, which is the phase the artist was in.
//
// The `fatal` and `msg` lines are the difference between a report that says "it ended
// while painting the first frame" and one that says what actually killed it. The crash
// handler is installed by `installCrashHandler`: a signal handler writes the signal and
// a backtrace straight to the log's file descriptor (async-signal-safe: `write` and
// `backtrace_symbols_fd`, nothing else), then lets the signal kill the process as it
// would have. A terminated C++ program reports through the same path.
#ifndef KOMA_UI_SESSION_LOG_H
#define KOMA_UI_SESSION_LOG_H

#include <QFile>
#include <QObject>
#include <QString>

#include <atomic>
#include <thread>

namespace koma::ui {

class SessionLog : public QObject {
    Q_OBJECT
    //! One sentence about the previous session, or empty when it ended cleanly. Read by
    //! the project browser, so a freeze names itself instead of being invisible.
    Q_PROPERTY(QString lastStall READ lastStall NOTIFY lastStallChanged)
    //! Where the log is. Printed once at start, so a person with a cable can find it.
    Q_PROPERTY(QString path READ path CONSTANT)
    //! The commit and build time of *this* package: the one thing a report needs in
    //! order to be about a build rather than about "the app".
    Q_PROPERTY(QString buildId READ buildId CONSTANT)

public:
    explicit SessionLog(QObject* parent = nullptr);
    ~SessionLog() override;

    QString lastStall() const { return m_lastStall; }
    QString path() const { return m_path; }
    QString buildId() const;

    //! What the application is doing now. Cheap: one line, flushed.
    Q_INVOKABLE void note(const QString& what);
    //! The event loop turned. Called by a timer in the window; throttled to 900 ms.
    Q_INVOKABLE void beat();
    //! The artist has read the report: it is not shown again.
    Q_INVOKABLE void clearReport();

    //! The whole evidence, as text, for a person with no cable: the build, the
    //! memory, the module table of the last two sessions and the raw log lines -
    //! notes, beats, stalls, the fatal signal and its backtrace. Shown on screen and
    //! copyable, because there is no adb on the tablet and a report that cannot leave
    //! the device is not a report.
    Q_INVOKABLE QString reportText() const;

    //! Resident memory of this process in megabytes, or -1 when it cannot be read.
    //! Read from /proc/self/statm: on Android that is the number the low-memory
    //! killer looks at, and it is the difference between "it crashed" and "it was
    //! killed".
    Q_INVOKABLE int memoryMb() const;

    //! Installs the fatal handlers: SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT and
    //! `std::terminate`, plus a Qt message handler that copies warnings and criticals
    //! into the log. `path` is the log's own file; it is opened append-only and never
    //! closed, so the handler needs no allocation and no Qt.
    static void installCrashHandler(const QString& path);

signals:
    void lastStallChanged();

private:
    void openForWriting();
    //! Writes the start address and path of every loaded shared object once per
    //! launch. Backtrace frames are raw addresses; these lines are what turns them
    //! into "inside libGLESv2_adreno.so" instead of "0x7f8c1a2b3c". Read from
    //! /proc/self/maps before any of the interesting libraries can move.
    void recordModules();
    void write(const QString& line, bool force);

    QFile m_file;
    QString m_path;
    QString m_lastStall;
    QString m_lastBuild;
    QString m_lastFatal;
    qint64 m_startedMs = 0;
    qint64 m_lastWriteMs = 0;
    //! The last beat, written by the GUI thread and read by the watchdog thread: the
    //! one number that says whether the window is still answering.
    std::atomic<qint64> m_lastBeatMs{0};
    std::atomic<bool> m_watchStop{false};
    std::thread m_watch;
    QString m_current;
    int m_messageLines = 0;
};

}  // namespace koma::ui

#endif  // KOMA_UI_SESSION_LOG_H
