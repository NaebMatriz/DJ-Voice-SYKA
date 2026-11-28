#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QStringList>

namespace djv {

/// Registers global hotkeys for the soundboard and the capture action.
///
/// Windows uses RegisterHotKey on a dedicated message-only window, so the
/// hotkeys work while another application has the focus. On other platforms
/// the class reports that global hotkeys are unavailable and the UI falls back
/// to in-window shortcuts.
class HotkeyManager : public QObject
{
    Q_OBJECT

public:
    explicit HotkeyManager(QObject* parent = nullptr);
    ~HotkeyManager() override;

    /// Registers `hotkey -> sampleId` bindings plus the capture hotkey.
    /// Returns false and fills `error` when the platform cannot do it or a
    /// combination is refused; already registered keys are released first.
    bool apply(const QHash<QString, qint64>& bindings, const QString& captureHotkey,
               QString* error = nullptr);
    void releaseAll();

    bool isSupported() const;
    QString backendName() const;

    /// Normalises user input such as "ctrl+shift+1" to "Ctrl+Shift+1".
    static QString normaliseKeyName(const QString& text);
    static bool isValidKeyName(const QString& text);

signals:
    void pressed(qint64 sampleId);
    void capturePressed();

private:
    struct Private;
    Private* d_;
};

} // namespace djv
