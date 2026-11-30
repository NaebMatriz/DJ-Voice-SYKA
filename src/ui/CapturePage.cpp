#include "ui/CapturePage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace djv {

namespace {

QString describeDevice(const CaptureDeviceInfo& device)
{
    return device.description.isEmpty() ? device.name : device.description;
}

} // namespace

CapturePage::CapturePage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(18);

    auto* title = new QLabel(QStringLiteral("Capture"), this);
    title->setObjectName(QStringLiteral("PageTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Choose what DJ Voice listens to and how much it keeps"),
                                this);
    subtitle->setObjectName(QStringLiteral("PageSubtitle"));
    root->addWidget(title);
    root->addWidget(subtitle);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("Card"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 18, 20, 20);
    cardLayout->setSpacing(14);

    auto* form = new QFormLayout;
    form->setSpacing(12);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto* deviceRow = new QHBoxLayout;
    deviceCombo_ = new QComboBox(card);
    deviceCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* refreshButton = new QPushButton(QStringLiteral("Refresh"), card);
    deviceRow->addWidget(deviceCombo_, 1);
    deviceRow->addWidget(refreshButton);
    form->addRow(QStringLiteral("Audio source"), deviceRow);

    auto* windowRow = new QHBoxLayout;
    windowCombo_ = new QComboBox(card);
    windowCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* refreshWindowsButton = new QPushButton(QStringLiteral("Refresh"), card);
    windowRow->addWidget(windowCombo_, 1);
    windowRow->addWidget(refreshWindowsButton);
    form->addRow(QStringLiteral("Application window"), windowRow);

    bufferSpin_ = new QDoubleSpinBox(card);
    bufferSpin_->setRange(3.0, 60.0);
    bufferSpin_->setSingleStep(1.0);
    bufferSpin_->setDecimals(0);
    bufferSpin_->setSuffix(QStringLiteral(" s"));
    form->addRow(QStringLiteral("Rolling buffer"), bufferSpin_);

    encodingCombo_ = new QComboBox(card);
    encodingCombo_->addItem(wavEncodingName(WavEncoding::Pcm16), static_cast<int>(WavEncoding::Pcm16));
    encodingCombo_->addItem(wavEncodingName(WavEncoding::Pcm24), static_cast<int>(WavEncoding::Pcm24));
    encodingCombo_->addItem(wavEncodingName(WavEncoding::Float32), static_cast<int>(WavEncoding::Float32));
    form->addRow(QStringLiteral("Save as"), encodingCombo_);

    hotkeyEdit_ = new QKeySequenceEdit(card);
    form->addRow(QStringLiteral("Capture hotkey"), hotkeyEdit_);

    startOnLaunch_ = new QCheckBox(QStringLiteral("Start capture when DJ Voice opens"), card);
    form->addRow(QString(), startOnLaunch_);

    cardLayout->addLayout(form);

    hintLabel_ = new QLabel(card);
    hintLabel_->setObjectName(QStringLiteral("Muted"));
    hintLabel_->setWordWrap(true);
    cardLayout->addWidget(hintLabel_);

    auto* divider = new QFrame(card);
    divider->setObjectName(QStringLiteral("Divider"));
    divider->setFrameShape(QFrame::HLine);
    cardLayout->addWidget(divider);

    auto* stateRow = new QHBoxLayout;
    toggleButton_ = new QPushButton(card);
    toggleButton_->setObjectName(QStringLiteral("Primary"));
    toggleButton_->setMinimumHeight(40);
    stateLabel_ = new QLabel(card);
    stateLabel_->setObjectName(QStringLiteral("Muted"));
    stateRow->addWidget(toggleButton_);
    stateRow->addWidget(stateLabel_, 1);
    cardLayout->addLayout(stateRow);

    root->addWidget(card);

    backendLabel_ = new QLabel(this);
    backendLabel_->setObjectName(QStringLiteral("Muted"));
    backendLabel_->setWordWrap(true);
    root->addWidget(backendLabel_);
    root->addStretch();

    connect(refreshButton, &QPushButton::clicked, this, &CapturePage::refreshDevices);
    connect(refreshWindowsButton, &QPushButton::clicked, this, &CapturePage::refreshDevices);
    connect(deviceCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0)
            return;
        QSignalBlocker windowBlocker(windowCombo_);
        windowCombo_->setCurrentIndex(0);
        applySource(deviceCombo_->itemData(index).toString());
    });
    connect(windowCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0)
            return;
        const QString windowId = windowCombo_->itemData(index).toString();
        if (windowId.isEmpty()) {
            applySource(deviceCombo_->currentData().toString());
            return;
        }
        applySource(windowId);
    });
    connect(bufferSpin_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        controller_->setBufferSeconds(value);
    });
    connect(encodingCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        controller_->setEncoding(static_cast<WavEncoding>(encodingCombo_->currentData().toInt()));
    });
    connect(hotkeyEdit_, &QKeySequenceEdit::editingFinished, this, [this] {
        const QString text = hotkeyEdit_->keySequence().toString(QKeySequence::PortableText);
        if (text.isEmpty())
            return;
        QString error;
        if (!controller_->setCaptureHotkey(text, &error)) {
            stateLabel_->setText(T(error));
            return;
        }
        emit hotkeyChanged(controller_->captureHotkey());
        stateLabel_->setText(
            T(QStringLiteral("Hotkey set to %1")).arg(controller_->captureHotkey()));
    });
    connect(startOnLaunch_, &QCheckBox::toggled, this,
            [this](bool checked) { controller_->setCaptureStartsOnLaunch(checked); });
    connect(toggleButton_, &QPushButton::clicked, this, [this] {
        if (controller_->isCapturing()) {
            controller_->stopCapture();
            stateLabel_->setText(T(QStringLiteral("Capture stopped.")));
            return;
        }
        QString error;
        if (!controller_->startCapture(&error))
            stateLabel_->setText(T(QStringLiteral("Could not start capture: %1")).arg(T(error)));
    });
    connect(controller_, &AppController::captureStateChanged, this, &CapturePage::updateState);
    connect(controller_, &AppController::errorOccurred, this, [this](const QString& message) {
        stateLabel_->setText(T(message));
    });

    refreshDevices();
    refresh();
    updateState(controller_->isCapturing());
    translateWidgets(this);
}

void CapturePage::applySource(const QString& id)
{
    QString error;
    if (!controller_->setDevice(id, &error))
        stateLabel_->setText(T(error));
    updateState(controller_->isCapturing());
}

void CapturePage::refreshDevices()
{
    {
        QSignalBlocker deviceBlocker(deviceCombo_);
        QSignalBlocker windowBlocker(windowCombo_);
        deviceCombo_->clear();
        windowCombo_->clear();

        QString error;
        const auto devices = controller_->devices(&error);
        if (devices.isEmpty()) {
            deviceCombo_->addItem(QStringLiteral("No capture device found"), QString());
            hintLabel_->setText(error.isEmpty() ? QStringLiteral("No audio outputs are available.")
                                                : error);
        } else {
            deviceCombo_->addItem(QStringLiteral("System default output"), QString());
            for (const CaptureDeviceInfo& device : devices)
                deviceCombo_->addItem(describeDevice(device), device.id);
            hintLabel_->setText(
                QStringLiteral("Loopback capture records what plays on the chosen output, not your "
                               "microphone. Pick a window below to record only that application."));
        }

        windowCombo_->addItem(QStringLiteral("No window captured"), QString());
        QString windowError;
        for (const CaptureDeviceInfo& window : controller_->windows(&windowError))
            windowCombo_->addItem(window.name, window.id);

        const QString current = controller_->deviceId();
        if (isWindowSourceId(current)) {
            const int index = windowCombo_->findData(current);
            if (index >= 0) {
                windowCombo_->setCurrentIndex(index);
                const int deviceIndex = deviceCombo_->findData(QString());
                if (deviceIndex >= 0)
                    deviceCombo_->setCurrentIndex(deviceIndex);
                return;
            }
        }
        if (!current.isEmpty()) {
            const int index = deviceCombo_->findData(current);
            if (index >= 0)
                deviceCombo_->setCurrentIndex(index);
        }
    }
    translateWidgets(this);
}

void CapturePage::refresh()
{
    QSignalBlocker bufferBlocker(bufferSpin_);
    bufferSpin_->setValue(controller_->bufferSeconds());

    QSignalBlocker encodingBlocker(encodingCombo_);
    const int encodingIndex = encodingCombo_->findData(static_cast<int>(controller_->encoding()));
    if (encodingIndex >= 0)
        encodingCombo_->setCurrentIndex(encodingIndex);

    QSignalBlocker hotkeyBlocker(hotkeyEdit_);
    hotkeyEdit_->setKeySequence(
        QKeySequence::fromString(controller_->captureHotkey(), QKeySequence::PortableText));

    QSignalBlocker launchBlocker(startOnLaunch_);
    startOnLaunch_->setChecked(controller_->captureStartsOnLaunch());

    backendLabel_->setText(T(QStringLiteral("Audio backend: %1. %2"))
                               .arg(controller_->backendName(),
                                    controller_->hotkeys()->backendName()));
    updateState(controller_->isCapturing());
    translateWidgets(this);
}

void CapturePage::updateState(bool capturing)
{
    toggleButton_->setText(capturing ? T(QStringLiteral("Stop capture"))
                                     : T(QStringLiteral("Start capture")));
    stateLabel_->setText(capturing ? T(QStringLiteral("Live — the rolling buffer is filling."))
                                   : T(QStringLiteral("Capture is stopped.")));
}

} // namespace djv
