#include "widgetdevicesettings.h"
#include "uistyle.h"
#include <QCheckBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QSettings>

WidgetDeviceSettings::WidgetDeviceSettings(RWELLCalibration *calibration, QWidget *parent)
    : QWidget(parent), calib(calibration)
{
    setFont(UiStyle::textFont());
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(9, 9, 9, 9);
    v->setSpacing(6);
    auto title = [&](const QString& t) {
        QLabel* l = new QLabel(t);
        l->setFont(UiStyle::font(16, true));
        l->setStyleSheet(UiStyle::label());
        v->addWidget(l);
    };
    auto name = [](const QString& t, const QString& tip = QString()) {
        QLabel* l = new QLabel(t);
        l->setStyleSheet(UiStyle::label());
        l->setToolTip(tip);
        l->setFont(UiStyle::textFont());
        l->setMinimumWidth(UiStyle::kSettingsLabelWidth);
        return l;
    };

    // измерение тока
    title("Измерение тока");
    QGridLayout* g = new QGridLayout();
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(6);
    checkInvert = new QCheckBox("Инверсия знака");
    checkInvert->setFocusPolicy(Qt::NoFocus);
    checkInvert->setFont(UiStyle::textFont());
    checkInvert->setToolTip("ВН на камере отрицательное, поэтому код АЦП от источника отрицательный. "
                            "С галочкой ток, фон и активность положительные. Измеренный фон переворачивается вместе со знаком.");
    g->addWidget(checkInvert, 0, 0, 1, 3);
    const QString adcTip = "Коды (отсч.), в которые упирается АЦП при зашкаливании. "
                           "Перегрузка и переход на менее чувствительный диапазон - от 95 % предела своего знака.";
    g->addWidget(name("Насыщение АЦП, отсч.", adcTip), 1, 0);
    editAdcNeg = new QLineEdit();
    editAdcPos = new QLineEdit();
    for(QLineEdit* e : {editAdcNeg, editAdcPos})
    {
        e->setFixedWidth(UiStyle::kSettingsFieldWidth);
        e->setFont(UiStyle::textFont());
        e->setToolTip(adcTip);
        connect(e, &QLineEdit::editingFinished, this, [this]() { applyAdc(); });
    }
    g->addWidget(editAdcNeg, 1, 1);
    g->addWidget(editAdcPos, 1, 2);
    const QString downTip = "Автовыбор диапазона переходит на более чувствительный, когда ток там займёт меньше этой доли "
                            "предела насыщения и продержится 3 с. Переход обратно - от 95 %; между порогами - запас против "
                            "частых переключений.";
    g->addWidget(name("Переход вниз, % шкалы", downTip), 2, 0);
    spinAutoDown = new QSpinBox();
    spinAutoDown->setRange(30, 90);
    spinAutoDown->setSuffix(" %");
    spinAutoDown->setFixedWidth(UiStyle::kSettingsFieldWidth);
    spinAutoDown->setFont(UiStyle::textFont());
    spinAutoDown->setToolTip(downTip);
    g->addWidget(spinAutoDown, 2, 1);
    g->setColumnStretch(3, 1);
    v->addLayout(g);

    // длительности замеров на вкладке "Активность"
    v->addSpacing(8);
    title("Замеры на вкладке «Активность»");
    QGridLayout* g2 = new QGridLayout();
    g2->setHorizontalSpacing(8);
    g2->setVerticalSpacing(6);
    spinBackgroundTime = new QSpinBox();
    spinBackgroundTime->setRange(6, 3600);
    spinBackgroundTime->setSuffix(" с");
    spinMeasureTime = new QSpinBox();
    spinMeasureTime->setRange(1, 3600);
    spinMeasureTime->setSuffix(" с");
    for(QSpinBox* sb : {spinBackgroundTime, spinMeasureTime})
    {
        sb->setFixedWidth(UiStyle::kSettingsFieldWidth);
        sb->setFont(UiStyle::textFont());
    }
    g2->addWidget(name("Замер фона", "Делится поровну на три диапазона (плюс ожидание успокоения после каждого переключения)"), 0, 0);
    g2->addWidget(spinBackgroundTime, 0, 1);
    g2->addWidget(name("Замер активности"), 1, 0);
    g2->addWidget(spinMeasureTime, 1, 1);
    g2->setColumnStretch(2, 1);
    v->addLayout(g2);

    // связь с прибором
    v->addSpacing(8);
    title("При обрыве связи");
    checkAutoReconnect = new QCheckBox("Переподключаться автоматически");
    checkAutoReconnect->setFocusPolicy(Qt::NoFocus);
    checkAutoReconnect->setFont(UiStyle::textFont());
    checkAutoReconnect->setToolTip("При потере связи (например, пропало питание прибора) программа сама пытается "
                                   "подключиться снова, пока связь не вернётся или не нажата кнопка связи. Запись в файл продолжается в тот же файл, фон сохраняется.");
    checkRestoreHV = new QCheckBox("Подавать прежнее высокое");
    checkRestoreHV->setFocusPolicy(Qt::NoFocus);
    checkRestoreHV->setFont(UiStyle::textFont());
    checkRestoreHV->setToolTip("После переподключения прибор включается с уставкой 0. С галочкой программа сама "
                               "подаёт прежнее высокое напряжение - без участия оператора.");
    v->addWidget(checkAutoReconnect);
    v->addWidget(checkRestoreHV);
    v->addStretch(1);

    refresh();
    connect(checkInvert, &QCheckBox::toggled, this, [this](bool on) {
        if(on != calib->invertSign())
        {
            calib->setInvertSign(on);
            emit calibrationChanged();
        }
    });
    connect(spinBackgroundTime, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int s) {
        calib->setBackgroundTimeSec(s);
        emit timesChanged();
    });
    connect(spinMeasureTime, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int s) {
        calib->setMeasureTimeSec(s);
        emit timesChanged();
    });
    connect(spinAutoDown, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int p) {
        calib->setAutoDownFraction(p / 100.0);
    });
    connect(checkAutoReconnect, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue("Connection/autoReconnect", on);
        checkRestoreHV->setEnabled(on);
    });
    connect(checkRestoreHV, &QCheckBox::toggled, this, [](bool on) {
        QSettings().setValue("Connection/restoreHV", on);
    });
}

void WidgetDeviceSettings::refresh()
{
    const QSignalBlocker b1(checkInvert), b2(spinBackgroundTime), b3(spinMeasureTime), b4(spinAutoDown),
                         b5(checkAutoReconnect), b6(checkRestoreHV);
    checkInvert->setChecked(calib->invertSign());
    editAdcNeg->setText(QString::number(calib->adcNegLimit()));
    editAdcPos->setText(QString::number(calib->adcPosLimit()));
    spinBackgroundTime->setValue(calib->backgroundTimeSec());
    spinMeasureTime->setValue(calib->measureTimeSec());
    spinAutoDown->setValue(qRound(calib->autoDownFraction() * 100.0));
    QSettings st;
    checkAutoReconnect->setChecked(st.value("Connection/autoReconnect", true).toBool());
    checkRestoreHV->setChecked(st.value("Connection/restoreHV", false).toBool());
    checkRestoreHV->setEnabled(checkAutoReconnect->isChecked());
}

void WidgetDeviceSettings::applyAdc()
{
    bool ok1 = false, ok2 = false;
    const int n = editAdcNeg->text().trimmed().toInt(&ok1);
    const int p = editAdcPos->text().trimmed().toInt(&ok2);
    if(ok1 && ok2 && n < 0 && p > 0)
    {
        calib->setAdcLimits(n, p);
    }
    else
    {
        QMessageBox::warning(this, "Насыщение АЦП", "Нижний предел - отрицательное целое, верхний - положительное, отсч.");
        editAdcNeg->setText(QString::number(calib->adcNegLimit()));
        editAdcPos->setText(QString::number(calib->adcPosLimit()));
    }
}
