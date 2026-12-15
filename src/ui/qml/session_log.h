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
//     start <epochMs>
//     note  <epochMs> <what the application was doing>
//     beat  <epochMs>                 (every half second, while the event loop turns)
//     quit  <epochMs>                 (only on a clean exit)
//
// A session whose last line is not `quit` did not end: it was killed, or it stopped
// responding. If the last beat is more than a few seconds before the file's own
// timestamp, the event loop had stopped turning — a freeze — and the report names the
// last note, which is the phase the artist was in.
#ifndef KOMA_UI_SESSION_LOG_H
#define KOMA_UI_SESSION_LOG_H

#include <QFile>
#include <QObject>
#include <QString>

namespace koma::ui {

class SessionLog : public QObject {
    Q_OBJECT
    //! One sentence about the previous session, or empty when it ended cleanly. Read by
    //! the project browser, so a freeze names itself instead of being invisible.
    Q_PROPERTY(QString lastStall READ lastStall NOTIFY lastStallChanged)
    //! Where the log is. Printed once at start, so a person with a cable can find it.
    Q_PROPERTY(QString path READ path CONSTANT)

public:
    explicit SessionLog(QObject* parent = nullptr);
    ~SessionLog() override;

    QString lastStall() const { return m_lastStall; }
    QString path() const { return m_path; }

    //! What the application is doing now. Cheap: one line, flushed.
    Q_INVOKABLE void note(const QString& what);
    //! The event loop turned. Called by a timer in the window; throttled to 900 ms.
    Q_INVOKABLE void beat();
    //! The artist has read the report: it is not shown again.
    Q_INVOKABLE void clearReport();

signals:
    void lastStallChanged();

private:
    void openForWriting();
    void write(const QString& line, bool force);

    QFile m_file;
    QString m_path;
    QString m_lastStall;
    QString m_current;      // the last note, included in a stall report
    qint64 m_lastWriteMs = 0;
    qint64 m_startedMs = 0;
};

}  // namespace koma::ui

#endif  // KOMA_UI_SESSION_LOG_H
