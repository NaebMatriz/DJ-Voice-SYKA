#include "i18n/Translator.h"

#include <QHash>

#include <iterator>

namespace djv {

namespace {

struct Entry {
    const char* source;
    const char* translation;
};

// Single source of truth for the interface: English text used in the code on
// the left, Russian shown to the user on the right. Placeholders such as %1 are
// kept verbatim.
constexpr Entry kEntries[] = {
    {"About", "О программе"},
    {"ABOUT", "О ПРОГРАММЕ"},
    {"Added a 500 ms fade in.", "Добавлено нарастание 500 мс."},
    {"Added a 500 ms fade out.", "Добавлено затухание 500 мс."},
    {"Always-on rolling capture of what you hear", "Постоянная запись того, что вы слышите"},
    {"Application audio", "Звук приложения"},
    {"Application window", "Окно приложения"},
    {"Assign sample", "Назначить сэмпл"},
    {"Assign sample…", "Назначить сэмпл…"},
    {"Audio backend: %1. %2", "Аудио: %1. %2"},
    {"Audio source", "Источник звука"},
    {"BUFFER LENGTH", "ДЛИНА БУФЕРА"},
    {"Buffer length set to %1 s", "Длина буфера: %1 с"},
    {"CAPTURE", "ЗАПИСЬ"},
    {"Cannot create the data folder %1", "Не удалось создать папку данных %1"},
    {"Capture", "Запись"},
    {"Capture hotkey", "Клавиша записи"},
    {"Capture is off, so there is no audio to save.", "Запись выключена, сохранять нечего."},
    {"Capture is stopped.", "Запись не идёт."},
    {"Capture stopped.", "Запись остановлена."},
    {"Captured", "Записано"},
    {"Capturing %1 at %2 Hz, %3 channel(s)", "Запись %1, %2 Гц, каналов: %3"},
    {"Choose what DJ Voice listens to and how much it keeps",
     "Что слушает DJ Voice и сколько он хранит"},
    {"Clear pad", "Очистить пэд"},
    {"Could not start capture: %1", "Не удалось начать запись: %1"},
    {"Could not update", "Не удалось обновить"},
    {"Dashboard", "Обзор"},
    {"Delete", "Удалить"},
    {"Delete failed", "Не удалось удалить"},
    {"Delete sample", "Удалить сэмпл"},
    {"Drag across the waveform to mark the part to keep.",
     "Протяните по волне, чтобы отметить нужный фрагмент."},
    {"Drag on the waveform to mark a section, then trim it.",
     "Протяните по волне, чтобы выделить фрагмент, затем обрежьте."},
    {"Edit", "Правка"},
    {"Edited sample", "Изменённый сэмпл"},
    {"Editor", "Редактор"},
    {"Empty pad", "Пустой пэд"},
    {"English", "English"},
    {"Error: ", "Ошибка: "},
    {"Every clip you kept, ready to play or edit",
     "Все сохранённые клипы — играть или править"},
    {"Fade in", "Нарастание"},
    {"Fade out", "Затухание"},
    {"Favourite", "В избранное"},
    {"Global hotkeys are Windows-only; in-window shortcuts are used here",
     "Глобальные горячие клавиши есть только в Windows; здесь работают сочетания внутри окна"},
    {"HOTKEYS AND AUDIO BACKEND", "ГОРЯЧИЕ КЛАВИШИ И АУДИО"},
    {"Hotkey set to %1", "Горячая клавиша: %1"},
    {"Hotkey: %1", "Клавиша: %1"},
    {"Hotkeys active: %1 to save, pads to play",
     "Горячие клавиши: %1 — сохранить, пэды — играть"},
    {"Import WAV…", "Импорт WAV…"},
    {"Import audio", "Импорт звука"},
    {"Language", "Язык"},
    {"Library", "Библиотека"},
    {"Live — the rolling buffer is filling.", "Идёт запись — буфер наполняется."},
    {"Loopback capture records what plays on the chosen output, not your microphone. Pick a "
     "window below to record only that application.",
     "Захват с вывода записывает то, что играет на выбранном устройстве, а не ваш микрофон. "
     "Выберите окно ниже, чтобы записывать только это приложение."},
    {"Load a sample to see its waveform", "Загрузите сэмпл, чтобы увидеть волну"},
    {"Longest first", "Сначала длинные"},
    {"Muted", "Без звука"},
    {"Name A–Z", "Имя А–Я"},
    {"New name:", "Новое имя:"},
    {"Newest first", "Сначала новые"},
    {"No audio outputs are available.", "Нет доступных устройств вывода."},
    {"No capture device found", "Устройство записи не найдено"},
    {"No capture device is available.", "Нет доступного устройства записи."},
    {"No sample open.", "Сэмпл не открыт."},
    {"No samples match that search.", "Ничего не найдено."},
    {"No window captured", "Не захватывать окно"},
    {"Normalise", "Нормализовать"},
    {"Normalised to −0.2 dBFS.", "Нормализовано до −0,2 dBFS."},
    {"Nothing saved yet. Hit the hotkey whenever something good happens.",
     "Пока ничего не сохранено. Нажмите горячую клавишу в нужный момент."},
    {"Nothing to save.", "Нечего сохранять."},
    {"Oldest first", "Сначала старые"},
    {"Only the sound of this window", "Только звук этого окна"},
    {"Open data folder", "Открыть папку данных"},
    {"Open library", "Открыть библиотеку"},
    {"Open samples folder", "Открыть папку сэмплов"},
    {"PLAYBACK", "ВОСПРОИЗВЕДЕНИЕ"},
    {"Pad hotkey", "Клавиша пэда"},
    {"Pad plays:", "Пэд играет:"},
    {"Pads play instantly, alone or on top of each other",
     "Пэды играют мгновенно, по одному или вместе"},
    {"Pads respond to their hotkeys from any application.",
     "Пэды срабатывают по клавишам из любого приложения."},
    {"Play", "Играть"},
    {"Play edited", "Играть изменённое"},
    {"Playing the edited audio (unsaved).", "Играет изменённый звук (не сохранён)."},
    {"Press the key combination for this pad:", "Нажмите сочетание клавиш для этого пэда:"},
    {"Preview is limited to clips under two minutes.",
     "Прослушивание ограничено клипами до двух минут."},
    {"RECENT SAMPLES", "ПОСЛЕДНИЕ СЭМПЛЫ"},
    {"Ready — %1", "Готово — %1"},
    {"Refresh", "Обновить"},
    {"Reloaded the file from disk, discarding edits.",
     "Файл перечитан с диска, правки отброшены."},
    {"Rename", "Переименовать"},
    {"Rename failed", "Не удалось переименовать"},
    {"Rename sample", "Переименовать сэмпл"},
    {"Revert", "Отменить правки"},
    {"Rolling buffer", "Скользящий буфер"},
    {"STORAGE", "ХРАНЕНИЕ"},
    {"Save as", "Сохранить как"},
    {"Save copy", "Сохранить копию"},
    {"Save failed", "Не удалось сохранить"},
    {"Save the last %1 s", "Сохранить последние %1 с"},
    {"Save the last 5 s", "Сохранить последние 5 с"},
    {"Saving %1 s…", "Сохранение %1 с…"},
    {"Saving failed: %1", "Не удалось сохранить: %1"},
    {"Search by name or category…", "Поиск по имени или категории…"},
    {"Selection: %1 s – %2 s (%3 s)", "Выделение: %1 с – %2 с (%3 с)"},
    {"Selection: none", "Выделение: нет"},
    {"Settings", "Настройки"},
    {"Some files were skipped", "Часть файлов пропущена"},
    {"Soundboard", "Сэмплборд"},
    {"Soundboard volume", "Громкость сэмплборда"},
    {"Start capture", "Начать запись"},
    {"Start capture when DJ Voice opens", "Начинать запись при запуске DJ Voice"},
    {"Still saving the previous sample — one moment.",
     "Ещё сохраняется предыдущий сэмпл — секунду."},
    {"Stop all", "Остановить всё"},
    {"Stop capture", "Остановить запись"},
    {"System default output", "Системный вывод по умолчанию"},
    {"That sample is no longer in the library.", "Этого сэмпла больше нет в библиотеке."},
    {"The audio file is missing.", "Аудиофайл отсутствует."},
    {"The buffer is still filling — try again in a second.",
     "Буфер ещё наполняется — попробуйте через секунду."},
    {"The hotkey service did not respond.", "Служба горячих клавиш не отвечает."},
    {"The hotkey service did not start.", "Служба горячих клавиш не запустилась."},
    {"The library is empty — capture something first.",
     "Библиотека пуста — сначала запишите звук."},
    {"The library is empty. Capture something with the hotkey.",
     "Библиотека пуста. Запишите звук горячей клавишей."},
    {"Too many sounds playing at once. Stop some first.",
     "Слишком много звуков сразу. Остановите часть."},
    {"Trim to selection", "Обрезать по выделению"},
    {"Trimmed to the selection.", "Обрезано по выделению."},
    {"Unfavourite", "Убрать из избранного"},
    {"VOICE", "ГОЛОС"},
    {"WAV audio (*.wav);;All files (*)", "Аудио WAV (*.wav);;Все файлы (*)"},
    {"Where your samples live and how playback behaves",
     "Где хранятся сэмплы и как работает воспроизведение"},
    {"Windows global hotkeys", "Глобальные горячие клавиши Windows"},
    {"capture is off", "запись выключена"},
    {"capture off", "запись выкл."},
    {"capture on", "запись вкл."},
    {"empty pad", "пустой пэд"},
    {"global, active in other apps", "глобальная, работает в других программах"},
    {"missing sample", "сэмпл отсутствует"},
    {"mono", "моно"},
    {"stereo", "стерео"},
    {"(edited)", "(изменён)"},
    {"← Back", "← Назад"},
    {"●  CAPTURE OFF", "●  ЗАПИСЬ ВЫКЛ."},
    {"●  CAPTURING", "●  ЗАПИСЬ"},
    {"Restart DJ Voice to apply the capture backend change",
     "Перезапустите DJ Voice, чтобы применить смену источника"},
    {"Audio backend: %1\nHotkeys: %2\nCapture hotkey: %3",
     "Аудио: %1\nГорячие клавиши: %2\nКлавиша записи: %3"},
    {"Samples: %1\nLibrary database: %2\nBuffered audio stays in memory only until you save it.",
     "Сэмплы: %1\nБаза библиотеки: %2\nЗахваченный звук хранится в памяти, пока вы его не сохраните."},
    {"DJ Voice %1 — always-on sample capture for streamers and DJs.\nBuilt with C++20 and Qt 6. "
     "The MVP covers capture, library, editor, soundboard and settings; effect racks and virtual "
     "microphone routing come next.",
     "DJ Voice %1 — постоянная запись сэмплов для стримеров и диджеев.\nНаписано на C++20 и Qt 6. "
     "В MVP есть запись, библиотека, редактор, сэмплборд и настройки; эффекты и виртуальный "
     "микрофон — дальше."},
    {"Windows WASAPI loopback", "WASAPI: системный звук Windows"},
    {"Development tone generator (build without WASAPI)",
     "Генератор тестового тона (сборка без WASAPI)"},
};

const QHash<QString, QString>& englishToRussian()
{
    static const QHash<QString, QString> map = [] {
        QHash<QString, QString> result;
        result.reserve(static_cast<int>(std::size(kEntries)));
        for (const Entry& entry : kEntries)
            result.insert(QString::fromUtf8(entry.source), QString::fromUtf8(entry.translation));
        return result;
    }();
    return map;
}

const QHash<QString, QString>& russianToEnglish()
{
    static const QHash<QString, QString> map = [] {
        QHash<QString, QString> result;
        result.reserve(static_cast<int>(std::size(kEntries)));
        for (const Entry& entry : kEntries)
            result.insert(QString::fromUtf8(entry.translation), QString::fromUtf8(entry.source));
        return result;
    }();
    return map;
}

Language g_language = Language::Russian;

} // namespace

Language language()
{
    return g_language;
}

void setLanguage(Language value)
{
    g_language = value;
}

Language languageFromCode(const QString& code)
{
    return code.startsWith(QStringLiteral("en"), Qt::CaseInsensitive) ? Language::English
                                                                     : Language::Russian;
}

QString languageCode(Language value)
{
    return value == Language::English ? QStringLiteral("en") : QStringLiteral("ru");
}

QString T(const QString& source)
{
    if (source.isEmpty())
        return source;
    const QHash<QString, QString>& forward = englishToRussian();
    const QHash<QString, QString>& backward = russianToEnglish();
    if (g_language == Language::Russian) {
        const auto it = forward.constFind(source);
        return it == forward.constEnd() ? source : it.value();
    }
    const auto it = backward.constFind(source);
    return it == backward.constEnd() ? source : it.value();
}

QString T(const char* source)
{
    return T(QString::fromUtf8(source));
}

} // namespace djv
