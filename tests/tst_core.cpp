#include "capture/CaptureFactory.h"
#include "capture/ToneCaptureSource.h"
#include "core/AudioProcessing.h"
#include "core/RingBuffer.h"
#include "core/SampleNaming.h"
#include "core/WavFile.h"
#include "i18n/Translator.h"
#include "library/Database.h"
#include "library/SampleLibrary.h"
#include "soundboard/HotkeyManager.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

using namespace djv;

namespace {

PcmBuffer makeTone(int sampleRate, int channels, int64_t frames, double frequency, double amplitude)
{
    PcmBuffer buffer;
    buffer.format = AudioFormat{sampleRate, channels};
    buffer.samples.resize(static_cast<size_t>(frames * channels));
    for (int64_t frame = 0; frame < frames; ++frame) {
        const float value = static_cast<float>(
            amplitude * std::sin(2.0 * M_PI * frequency * static_cast<double>(frame) / sampleRate));
        for (int ch = 0; ch < channels; ++ch)
            buffer.samples[static_cast<size_t>(frame * channels + ch)] = value;
    }
    return buffer;
}

} // namespace

class CoreTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    // --- translations ------------------------------------------------------
    void translationSwitchesBothWays()
    {
        const Language previous = language();
        setLanguage(Language::Russian);
        QCOMPARE(T(QStringLiteral("Capture")), QStringLiteral("Запись"));
        QCOMPARE(T(QStringLiteral("Settings")), QStringLiteral("Настройки"));
        QCOMPARE(T(QStringLiteral("Device without a translation")),
                 QStringLiteral("Device without a translation"));

        setLanguage(Language::English);
        QCOMPARE(T(QStringLiteral("Запись")), QStringLiteral("Capture"));
        QCOMPARE(T(QStringLiteral("Настройки")), QStringLiteral("Settings"));
        QCOMPARE(T(QStringLiteral("Settings")), QStringLiteral("Settings"));
        setLanguage(previous);
    }

    // --- ring buffer -------------------------------------------------------
    void ringBufferReturnsOnlyNewestFrames()
    {
        RingBuffer ring(AudioFormat{1000, 1}, 0.01); // 10 frames
        QCOMPARE(ring.capacityFrames(), 10);

        float samples[25];
        for (int i = 0; i < 25; ++i)
            samples[i] = static_cast<float>(i);
        ring.push(samples, 25);

        PcmBuffer out;
        QVERIFY(ring.readLast(10, &out));
        QCOMPARE(out.frames(), 10);
        QCOMPARE(out.samples.front(), 15.0f);
        QCOMPARE(out.samples.back(), 24.0f);
    }

    void ringBufferClampsToAvailableData()
    {
        RingBuffer ring(AudioFormat{1000, 2}, 1.0);
        const float frames[6] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
        ring.push(frames, 3);

        PcmBuffer out;
        QVERIFY(ring.readLast(1000, &out));
        QCOMPARE(out.frames(), 3);
        QCOMPARE(out.samples[4], 0.5f);
    }

    void ringBufferHandlesWrapAround()
    {
        RingBuffer ring(AudioFormat{1000, 1}, 0.008); // 8 frames
        float first[6] = {1, 2, 3, 4, 5, 6};
        ring.push(first, 6);
        float second[4] = {7, 8, 9, 10};
        ring.push(second, 4);

        PcmBuffer out;
        QVERIFY(ring.readLast(8, &out));
        const std::vector<float> expected = {3, 4, 5, 6, 7, 8, 9, 10};
        QCOMPARE(out.samples, expected);
    }

    void ringBufferEmptyReadReportsFalse()
    {
        RingBuffer ring(AudioFormat{48000, 2}, 5.0);
        PcmBuffer out;
        QVERIFY(!ring.readLast(48000, &out));
        QVERIFY(out.samples.empty());
    }

    void ringBufferSilenceAndPeak()
    {
        RingBuffer ring(AudioFormat{48000, 2}, 1.0);
        ring.pushSilence(4800);
        QVERIFY(ring.recentPeak() < 1e-6f);

        std::vector<float> loud(4800 * 2, 0.5f);
        ring.push(loud.data(), 4800);
        QVERIFY(std::abs(ring.recentPeak() - 0.5f) < 1e-5f);
    }

    void ringBufferFormatChangeKeepsCapacitySeconds()
    {
        RingBuffer ring(AudioFormat{48000, 2}, 2.0);
        ring.setFormat(AudioFormat{44100, 2});
        QCOMPARE(ring.capacitySeconds(), 2.0);
        QCOMPARE(ring.capacityFrames(), 88200);
    }

    // --- wav ---------------------------------------------------------------
    void wavRoundTripPcm16()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("tone.wav"));
        const PcmBuffer original = makeTone(48000, 2, 4800, 440.0, 0.5);

        QString error;
        QVERIFY2(writeWav(path, original, WavEncoding::Pcm16, &error), qPrintable(error));
        QVERIFY(QFile::exists(path));

        PcmBuffer loaded;
        QVERIFY2(readWav(path, &loaded, &error), qPrintable(error));
        QCOMPARE(loaded.format.sampleRate, 48000);
        QCOMPARE(loaded.format.channels, 2);
        QCOMPARE(loaded.frames(), original.frames());
        QCOMPARE(loaded.durationMs(), int64_t(100));

        for (size_t i = 0; i < loaded.samples.size(); i += 97)
            QVERIFY(std::abs(loaded.samples[i] - original.samples[i]) < 0.001f);
    }

    void wavRoundTripFloat32()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("float.wav"));
        const PcmBuffer original = makeTone(44100, 1, 4410, 220.0, 0.8);

        QString error;
        QVERIFY2(writeWav(path, original, WavEncoding::Float32, &error), qPrintable(error));

        PcmBuffer loaded;
        QVERIFY2(readWav(path, &loaded, &error), qPrintable(error));
        QCOMPARE(loaded.format.channels, 1);
        QCOMPARE(loaded.frames(), int64_t(4410));
        for (size_t i = 0; i < loaded.samples.size(); i += 53)
            QVERIFY(std::abs(loaded.samples[i] - original.samples[i]) < 1e-6f);
    }

    void wavRoundTripPcm24()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pcm24.wav"));
        const PcmBuffer original = makeTone(48000, 2, 960, 1000.0, 0.25);

        QString error;
        QVERIFY2(writeWav(path, original, WavEncoding::Pcm24, &error), qPrintable(error));

        PcmBuffer loaded;
        QVERIFY2(readWav(path, &loaded, &error), qPrintable(error));
        QCOMPARE(loaded.frames(), int64_t(960));
        for (size_t i = 0; i < loaded.samples.size(); i += 31)
            QVERIFY(std::abs(loaded.samples[i] - original.samples[i]) < 1e-4f);
    }

    void wavRejectsGarbage()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("garbage.wav"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not a wave file");
        file.close();

        PcmBuffer buffer;
        QString error;
        QVERIFY(!readWav(path, &buffer, &error));
        QVERIFY(!error.isEmpty());
    }

    // --- naming ------------------------------------------------------------
    void namingAvoidsOverwriting()
    {
        QTemporaryDir dir;
        const QDir folder(dir.path());
        const QDateTime when(QDate(2024, 5, 1), QTime(21, 15, 8));

        const QString first = uniqueFilePath(folder, formatSampleName(when));
        QCOMPARE(QFileInfo(first).fileName(), QStringLiteral("2024-05-01_21-15-08.wav"));
        QFile file(first);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        const QString second = uniqueFilePath(folder, formatSampleName(when));
        QCOMPARE(QFileInfo(second).fileName(), QStringLiteral("2024-05-01_21-15-08-2.wav"));
    }

    // --- processing --------------------------------------------------------
    void processingNormaliseAndSlice()
    {
        PcmBuffer buffer = makeTone(48000, 2, 4800, 200.0, 0.2);
        audio::normalize(buffer, 1.0f);
        QVERIFY(audio::peak(buffer) > 0.99f);

        const PcmBuffer half = audio::slice(buffer, 0, 2400);
        QCOMPARE(half.frames(), int64_t(2400));
        QCOMPARE(half.format.channels, 2);
    }

    void processingFadeTaperEnds()
    {
        PcmBuffer buffer = makeTone(48000, 1, 4800, 100.0, 1.0);
        audio::fade(buffer, 480, true, true);
        QVERIFY(std::abs(buffer.samples.front()) < 0.01f);
        QVERIFY(std::abs(buffer.samples.back()) < 0.01f);

        // The middle keeps its level: a unit sine has an RMS of ~0.707 there.
        const auto from = static_cast<size_t>(2400 - 480);
        const auto to = static_cast<size_t>(2400 + 480);
        double energy = 0.0;
        for (size_t i = from; i < to; ++i)
            energy += static_cast<double>(buffer.samples[i]) * buffer.samples[i];
        const double rms = std::sqrt(energy / static_cast<double>(to - from));
        QVERIFY(rms > 0.6);
    }

    // --- database ----------------------------------------------------------
    void databaseCrudAndSearch()
    {
        QTemporaryDir dir;
        Database db;
        QString error;
        QVERIFY2(db.open(dir.filePath(QStringLiteral("library.sqlite")), &error), qPrintable(error));

        SampleRecord record;
        record.name = QStringLiteral("Airhorn");
        record.path = dir.filePath(QStringLiteral("airhorn.wav"));
        record.category = QStringLiteral("FX");
        record.durationMs = 1200;
        record.sampleRate = 48000;
        record.channels = 2;
        record.createdAt = QDateTime::currentDateTime();

        const qint64 id = db.insertSample(record, &error);
        QVERIFY2(id > 0, qPrintable(error));

        QCOMPARE(db.samples().size(), 1);
        QVERIFY(db.samples(QStringLiteral("airhorn")).size() == 1);
        QVERIFY(db.samples(QStringLiteral("nope")).isEmpty());

        SampleRecord loaded = db.sample(id);
        QCOMPARE(loaded.name, QStringLiteral("Airhorn"));
        QCOMPARE(loaded.durationMs, int64_t(1200));

        loaded.name = QStringLiteral("Big airhorn");
        loaded.favorite = true;
        QVERIFY2(db.updateSample(loaded, &error), qPrintable(error));
        QCOMPARE(db.sample(id).favorite, true);

        QVERIFY2(db.setBinding(QStringLiteral("F1"), id, &error), qPrintable(error));
        QCOMPARE(db.bindings().value(QStringLiteral("F1")), id);
        QVERIFY2(db.clearBinding(QStringLiteral("F1"), &error), qPrintable(error));
        QVERIFY(db.bindings().isEmpty());

        QVERIFY2(db.setBinding(QStringLiteral("F2"), id, &error), qPrintable(error));
        QVERIFY2(db.deleteSample(id, &error), qPrintable(error));
        QVERIFY(db.samples().isEmpty());
        QVERIFY(db.bindings().isEmpty()); // cascade removes the binding
    }

    void librarySavesAndRemovesCapture()
    {
        QTemporaryDir dir;
        SampleLibrary library;
        QString error;
        QVERIFY2(library.open(dir.filePath(QStringLiteral("db.sqlite")),
                              dir.filePath(QStringLiteral("samples")), &error),
                 qPrintable(error));

        QSignalSpy spy(&library, &SampleLibrary::changed);
        const PcmBuffer buffer = makeTone(48000, 2, 24000, 300.0, 0.4);
        const auto record = library.saveCapture(buffer, WavEncoding::Pcm16,
                                                QStringLiteral("My clip"), &error);
        QVERIFY2(record.has_value(), qPrintable(error));
        QVERIFY(QFile::exists(record->path));
        QCOMPARE(record->name, QStringLiteral("My clip"));
        QCOMPARE(record->durationMs, int64_t(500));
        QVERIFY(spy.count() >= 1);

        PcmBuffer loaded;
        QVERIFY(library.loadAudio(*record, &loaded, &error));
        QCOMPARE(loaded.frames(), int64_t(24000));

        QVERIFY2(library.remove(record->id, &error), qPrintable(error));
        QVERIFY(!QFile::exists(record->path));
        QVERIFY(library.samples().isEmpty());
    }

    void libraryImportsExternalFile()
    {
        QTemporaryDir dir;
        const QString source = dir.filePath(QStringLiteral("outside.wav"));
        QString error;
        QVERIFY(writeWav(source, makeTone(48000, 2, 4800, 500.0, 0.3), WavEncoding::Pcm16, &error));

        SampleLibrary library;
        QVERIFY(library.open(dir.filePath(QStringLiteral("db.sqlite")),
                              dir.filePath(QStringLiteral("samples")), &error));
        const auto record = library.importFile(source, &error);
        QVERIFY2(record.has_value(), qPrintable(error));
        QVERIFY(QFile::exists(record->path));
        QVERIFY(record->path != source);
        QCOMPARE(library.samples().size(), 1);
    }

    // --- hotkey names ------------------------------------------------------
    void hotkeyNamesAreNormalised()
    {
        QCOMPARE(HotkeyManager::normaliseKeyName(QStringLiteral("ctrl+shift+1")),
                 QStringLiteral("Ctrl+Shift+1"));
        QVERIFY(HotkeyManager::isValidKeyName(QStringLiteral("F10")));
        QVERIFY(!HotkeyManager::isValidKeyName(QString()));
    }

    // --- capture plumbing --------------------------------------------------
    void ringBufferFeedsFromCaptureSource()
    {
        QString error;
        auto native = createCaptureSource(QString(), &error);
        QVERIFY(native != nullptr);
        native.reset();

        ToneCaptureSource source;
        QVERIFY(source.format().isValid());

        RingBuffer ring(source.format(), 0.5);
        QObject context;
        source.setSink([&ring, &source](const float* frames, int64_t count) {
            const AudioFormat format = source.format();
            if (format != ring.format())
                ring.setFormat(format);
            ring.push(frames, count);
        });

        QVERIFY2(source.start(&error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(ring.availableFrames() > 0, 2000);
        source.stop();
        QVERIFY(!source.isRunning());
        QVERIFY(ring.availableFrames() > 0);

        PcmBuffer buffer;
        QVERIFY(ring.readLast(ring.availableFrames(), &buffer));
        QVERIFY(!buffer.empty());
        QCOMPARE(buffer.format.channels, source.format().channels);
    }
};

QTEST_MAIN(CoreTests)
#include "tst_core.moc"
