#include "soundboard/HotkeyManager.h"

#include "i18n/Translator.h"

#include <QKeySequence>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace djv {

namespace {

#ifdef Q_OS_WIN
constexpr int kCaptureHotkeyId = 0x4000;
constexpr UINT WM_APPLY_HOTKEYS = WM_APP + 0x51;

bool keyToVirtualKey(const QKeySequence& sequence, UINT* modifiers, UINT* virtualKey)
{
    if (sequence.isEmpty())
        return false;

    UINT mods = 0;
    UINT vk = 0;
    const QKeyCombination combination = sequence[0];
    const Qt::KeyboardModifiers qtMods = combination.keyboardModifiers();
    if (qtMods & Qt::ControlModifier)
        mods |= MOD_CONTROL;
    if (qtMods & Qt::ShiftModifier)
        mods |= MOD_SHIFT;
    if (qtMods & Qt::AltModifier)
        mods |= MOD_ALT;
    if (qtMods & Qt::MetaModifier)
        mods |= MOD_WIN;

    const int key = combination.key();
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        vk = static_cast<UINT>('A' + (key - Qt::Key_A));
    else if (key >= Qt::Key_0 && key <= Qt::Key_9)
        vk = static_cast<UINT>('0' + (key - Qt::Key_0));
    else if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
        vk = static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));
    else {
        switch (key) {
        case Qt::Key_Space: vk = VK_SPACE; break;
        case Qt::Key_Return:
        case Qt::Key_Enter: vk = VK_RETURN; break;
        case Qt::Key_Tab: vk = VK_TAB; break;
        case Qt::Key_Escape: vk = VK_ESCAPE; break;
        case Qt::Key_Backspace: vk = VK_BACK; break;
        case Qt::Key_Insert: vk = VK_INSERT; break;
        case Qt::Key_Delete: vk = VK_DELETE; break;
        case Qt::Key_Home: vk = VK_HOME; break;
        case Qt::Key_End: vk = VK_END; break;
        case Qt::Key_PageUp: vk = VK_PRIOR; break;
        case Qt::Key_PageDown: vk = VK_NEXT; break;
        case Qt::Key_Left: vk = VK_LEFT; break;
        case Qt::Key_Right: vk = VK_RIGHT; break;
        case Qt::Key_Up: vk = VK_UP; break;
        case Qt::Key_Down: vk = VK_DOWN; break;
        case Qt::Key_Minus: vk = VK_OEM_MINUS; break;
        case Qt::Key_Equal: vk = VK_OEM_PLUS; break;
        case Qt::Key_BracketLeft: vk = VK_OEM_4; break;
        case Qt::Key_BracketRight: vk = VK_OEM_6; break;
        case Qt::Key_Backslash: vk = VK_OEM_5; break;
        case Qt::Key_Semicolon: vk = VK_OEM_1; break;
        case Qt::Key_Apostrophe: vk = VK_OEM_7; break;
        case Qt::Key_Comma: vk = VK_OEM_COMMA; break;
        case Qt::Key_Period: vk = VK_OEM_PERIOD; break;
        case Qt::Key_Slash: vk = VK_OEM_2; break;
        case Qt::Key_QuoteLeft: vk = VK_OEM_3; break;
        case Qt::Key_MediaPlay: vk = VK_MEDIA_PLAY_PAUSE; break;
        case Qt::Key_MediaNext: vk = VK_MEDIA_NEXT_TRACK; break;
        case Qt::Key_MediaPrevious: vk = VK_MEDIA_PREV_TRACK; break;
        case Qt::Key_VolumeMute: vk = VK_VOLUME_MUTE; break;
        default: return false;
        }
    }

    *modifiers = mods;
    *virtualKey = vk;
    return true;
}
#endif

} // namespace

struct HotkeyManager::Private {
    HotkeyManager* owner = nullptr;

#ifdef Q_OS_WIN
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<DWORD> threadId{0};
    std::atomic<bool> workerReady{false};

    std::mutex mutex;
    std::condition_variable cv;
    QHash<QString, qint64> desired;
    QString desiredCapture;
    bool requestPending = false;
    bool resultReady = false;
    QString resultError;
#endif
};

HotkeyManager::HotkeyManager(QObject* parent)
    : QObject(parent)
    , d_(new Private)
{
    d_->owner = this;
#ifdef Q_OS_WIN
    d_->thread = std::thread([this] {
        MSG msg;
        // Force creation of this thread's message queue.
        PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
        d_->threadId.store(GetCurrentThreadId());
        d_->workerReady.store(true);

        // id -> sample (0 marks the capture hotkey)
        QHash<int, qint64> registered;
        std::vector<int> registeredIds;

        while (!d_->stop.load()) {
            const BOOL result = GetMessageW(&msg, nullptr, 0, 0);
            if (result == 0 || result == -1)
                break;

            if (msg.message == WM_APPLY_HOTKEYS) {
                QHash<QString, qint64> bindings;
                QString capture;
                {
                    std::lock_guard lock(d_->mutex);
                    bindings = d_->desired;
                    capture = d_->desiredCapture;
                    d_->requestPending = false;
                }

                for (int id : registeredIds)
                    UnregisterHotKey(nullptr, id);
                registeredIds.clear();
                registered.clear();

                QString failure;
                int nextId = 1;
                auto registerOne = [&](int id, const QString& key, qint64 sampleId) {
                    UINT mods = 0;
                    UINT vk = 0;
                    if (!keyToVirtualKey(QKeySequence::fromString(key, QKeySequence::PortableText),
                                         &mods, &vk)) {
                        if (failure.isEmpty())
                            failure = QStringLiteral("\"%1\" is not a supported hotkey.").arg(key);
                        return;
                    }
                    if (!RegisterHotKey(nullptr, id, mods | MOD_NOREPEAT, vk)) {
                        if (failure.isEmpty())
                            failure = QStringLiteral(
                                "\"%1\" is already used by Windows or another application.")
                                          .arg(key);
                        return;
                    }
                    registeredIds.push_back(id);
                    registered.insert(id, sampleId);
                };

                const auto keys = bindings.keys();
                for (const QString& key : keys)
                    registerOne(nextId++, key, bindings.value(key));
                if (!capture.trimmed().isEmpty())
                    registerOne(kCaptureHotkeyId, capture, 0);

                {
                    std::lock_guard lock(d_->mutex);
                    d_->resultError = failure;
                    d_->resultReady = true;
                }
                d_->cv.notify_all();
                continue;
            }

            if (msg.message == WM_HOTKEY) {
                const int id = static_cast<int>(msg.wParam);
                if (id == kCaptureHotkeyId) {
                    QMetaObject::invokeMethod(
                        this, [this] { emit capturePressed(); }, Qt::QueuedConnection);
                } else if (registered.contains(id)) {
                    const qint64 sampleId = registered.value(id);
                    QMetaObject::invokeMethod(
                        this, [this, sampleId] { emit pressed(sampleId); },
                        Qt::QueuedConnection);
                }
            }
        }

        for (int id : registeredIds)
            UnregisterHotKey(nullptr, id);
    });
#endif
}

HotkeyManager::~HotkeyManager()
{
#ifdef Q_OS_WIN
    d_->stop.store(true);
    if (d_->threadId.load() != 0)
        PostThreadMessageW(d_->threadId.load(), WM_QUIT, 0, 0);
    if (d_->thread.joinable())
        d_->thread.join();
#endif
    delete d_;
}

bool HotkeyManager::isSupported() const
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

QString HotkeyManager::backendName() const
{
#ifdef Q_OS_WIN
    return T(QStringLiteral("Windows global hotkeys"));
#else
    return T(QStringLiteral("Global hotkeys are Windows-only; in-window shortcuts are used here"));
#endif
}

bool HotkeyManager::apply(const QHash<QString, qint64>& bindings, const QString& captureHotkey,
                          QString* error)
{
#ifdef Q_OS_WIN
    for (int attempt = 0; attempt < 200 && !d_->workerReady.load(); ++attempt)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    if (!d_->workerReady.load()) {
        if (error)
            *error = QStringLiteral("The hotkey service did not start.");
        return false;
    }

    {
        std::lock_guard lock(d_->mutex);
        d_->desired = bindings;
        d_->desiredCapture = captureHotkey;
        d_->requestPending = true;
        d_->resultReady = false;
        d_->resultError.clear();
    }
    PostThreadMessageW(d_->threadId.load(), WM_APPLY_HOTKEYS, 0, 0);

    std::unique_lock lock(d_->mutex);
    if (!d_->cv.wait_for(lock, std::chrono::seconds(2), [this] { return d_->resultReady; })) {
        if (error)
            *error = QStringLiteral("The hotkey service did not respond.");
        return false;
    }
    if (!d_->resultError.isEmpty()) {
        if (error)
            *error = d_->resultError;
        return false;
    }
    return true;
#else
    Q_UNUSED(bindings);
    Q_UNUSED(captureHotkey);
    if (error)
        *error = backendName();
    return false;
#endif
}

void HotkeyManager::releaseAll()
{
#ifdef Q_OS_WIN
    QString ignored;
    apply({}, QString(), &ignored);
#endif
}

QString HotkeyManager::normaliseKeyName(const QString& text)
{
    const QKeySequence sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
    if (sequence.isEmpty())
        return text.trimmed();
    return sequence.toString(QKeySequence::PortableText);
}

bool HotkeyManager::isValidKeyName(const QString& text)
{
    return !QKeySequence::fromString(text, QKeySequence::PortableText).isEmpty();
}

} // namespace djv
