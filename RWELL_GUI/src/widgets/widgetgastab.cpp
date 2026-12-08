#include "widgetgastab.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMessageBox>
#include <QDate>
#include <QFont>
#include <QComboBox>

WidgetGasTab::WidgetGasTab(RWELLCalibration *calibration, QWidget *parent)
    : QWidget(parent), calib(calibration)
{
    QFont font;
    font.setFamily("Inter");
    font.setPixelSize(15);
    setFont(font);

    // газ в камере: P/T пропорционально массе газа в герметичном объёме
    QGridLayout* gg = new QGridLayout(this);
    gg->setContentsMargins(8, 8, 8, 8);
    setToolTip("Масса газа в герметичной камере пропорциональна P/T. Сравнение с моментом заправки.");
    // диагностика датчиков: что приходит в кадре и сколько секунд значение не менялось
    labelRaw = new QLabel("Датчики: нет данных");
    labelRaw->setStyleSheet("color: rgb(90,90,90);");
    labelRaw->setToolTip("Значения из кадра прибора без обработки: P (ат×10000) и t (°C×100), в скобках - сырые коды датчиков.\n"
                         "В скобках - сколько секунд без изменений: значение / сырой код. "
                         "Если сырой код меняется, а P или t нет - вопрос к пересчёту в прошивке; "
                         "если не меняется и сырой код - к датчику или его опросу.");
    gg->addWidget(labelRaw, 5, 0, 1, 5);
    gg->setVerticalSpacing(4);
    labelGasNow = new QLabel("—");
    labelGasRef = new QLabel("—");
    labelGasDev = new QLabel("—");
    QFont bold = font;
    bold.setBold(true);
    labelGasDev->setFont(bold);
    gg->addWidget(new QLabel("Сейчас:"), 0, 0);
    gg->addWidget(labelGasNow, 0, 1, 1, 4);
    gg->addWidget(new QLabel("При заправке:"), 1, 0);
    gg->addWidget(labelGasRef, 1, 1, 1, 4);
    gg->addWidget(new QLabel("Отклонение:"), 2, 0);
    gg->addWidget(labelGasDev, 2, 1, 1, 4);
    editGasP = new QLineEdit();
    editGasP->setPlaceholderText("ат");
    editGasP->setMaximumWidth(80);
    editGasT = new QLineEdit();
    editGasT->setPlaceholderText("°C");
    editGasT->setMaximumWidth(70);
    editGasNote = new QLineEdit();
    editGasNote->setPlaceholderText("дата / примечание");
    QPushButton* bSet = new QPushButton("Задать");
    bSet->setToolTip("Задать опорные P и t (из протокола заправки)");
    QPushButton* bTake = new QPushButton("Взять текущее");
    bTake->setToolTip("Опорное = текущее усреднённое P и t (сразу после заправки)");
    QPushButton* bReset = new QPushButton("Сбросить");
    for(QPushButton* b : {bSet, bTake, bReset}) b->setFocusPolicy(Qt::NoFocus);
    QGridLayout* hRef = new QGridLayout();
    hRef->setHorizontalSpacing(8);
    hRef->addWidget(new QLabel("При заправке: P, ат:"), 0, 0);
    hRef->addWidget(editGasP, 0, 1);
    hRef->addWidget(new QLabel("t, °C:"), 0, 2);
    hRef->addWidget(editGasT, 0, 3);
    hRef->addWidget(bSet, 0, 4);
    hRef->addWidget(new QLabel("Примечание:"), 1, 0);
    hRef->addWidget(editGasNote, 1, 1, 1, 4);
    hRef->setColumnStretch(5, 1);
    gg->addLayout(hRef, 3, 0, 1, 5);
    spinGasWindow = new QSpinBox();
    spinGasWindow->setRange(1, 3600);
    spinGasWindow->setSuffix(" с");
    spinGasWindow->setValue(calib->gasAverageSec());
    spinGasWindow->setToolTip("Окно усреднения P и t");
    QHBoxLayout* hB = new QHBoxLayout();
    hB->addWidget(new QLabel("Усреднение:"));
    hB->addWidget(spinGasWindow);
    hB->addSpacing(16);
    hB->addWidget(new QLabel("График:"));
    comboGraph = new QComboBox();
    comboGraph->addItems(QStringList() << "P/T, ат/К" << "P, ат" << "t, °C");
    hB->addWidget(comboGraph);
    hB->addStretch(1);
    hB->addWidget(bTake);
    hB->addWidget(bReset);
    gg->addLayout(hB, 4, 0, 1, 5);
    gg->setColumnStretch(4, 1);
    connect(bSet, SIGNAL(clicked()), this, SLOT(onGasSetReference()));
    connect(comboGraph, SIGNAL(currentIndexChanged(int)), this, SIGNAL(graphSelectionChanged(int)));
    connect(bTake, SIGNAL(clicked()), this, SLOT(onGasTakeCurrent()));
    connect(bReset, SIGNAL(clicked()), this, SLOT(onGasReset()));
    connect(spinGasWindow, SIGNAL(valueChanged(int)), this, SLOT(onGasWindowChanged(int)));
    refreshGas();
}

void WidgetGasTab::onGas(bool valid, double pAt, double tC, double windowSec)
{
    gasValid = valid;
    gasP = pAt;
    gasT = tC;
    if(valid)
    {
        labelGasNow->setText(QString("P = %1 ат, t = %2 °C, P/T = %3 ат/К (за %4 с)")
                             .arg(pAt, 0, 'f', 4).arg(tC, 0, 'f', 2)
                             .arg(RWELLCalibration::ptRatio(pAt, tC), 0, 'f', 7)
                             .arg(windowSec, 0, 'f', 0));
    }
    else
    {
        labelGasNow->setText("нет данных");
    }
    refreshGas();
}

void WidgetGasTab::onRawFrame(int p, int t, int pRaw, int tRaw)
{
    if(!rawStarted)
    {
        rawStarted = true;
        rawClock.start();
        rawShowClock.start();
        lastP = p; lastT = t; lastPRaw = pRaw; lastTRaw = tRaw;
        changedP = changedT = changedPRaw = changedTRaw = 0;
    }
    const qint64 now = rawClock.elapsed();
    if(p != lastP) { lastP = p; changedP = now; }
    if(t != lastT) { lastT = t; changedT = now; }
    if(pRaw != lastPRaw) { lastPRaw = pRaw; changedPRaw = now; }
    if(tRaw != lastTRaw) { lastTRaw = tRaw; changedTRaw = now; }
    if(rawShowClock.elapsed() < 250)
    {
        return;
    }
    rawShowClock.restart();
    auto age = [now](qint64 changed) { return QString::number((now - changed) / 1000); };
    labelRaw->setText(QString("Кадр: P = %1, сырой %2 (без изменений %3 / %4 с);   t = %5, сырой %6 (%7 / %8 с)")
                      .arg(p).arg(pRaw).arg(age(changedP)).arg(age(changedPRaw))
                      .arg(t).arg(tRaw).arg(age(changedT)).arg(age(changedTRaw)));
}

void WidgetGasTab::refreshGas()
{
    if(!calib->gasReferenceSet())
    {
        labelGasRef->setText("не задано");
        labelGasDev->setText("—");
        return;
    }
    labelGasRef->setText(QString("P = %1 ат, t = %2 °C, P/T = %3 ат/К%4")
                         .arg(calib->gasRefP(), 0, 'f', 4).arg(calib->gasRefT(), 0, 'f', 2)
                         .arg(calib->gasRefPT(), 0, 'f', 7)
                         .arg(calib->gasRefNote().isEmpty() ? QString() : "  (" + calib->gasRefNote() + ")"));
    if(gasValid && calib->gasRefPT() > 0)
    {
        const double dev = (RWELLCalibration::ptRatio(gasP, gasT) / calib->gasRefPT() - 1.0) * 100.0;
        labelGasDev->setText(QString("%1%2 %").arg(dev >= 0 ? "+" : "").arg(dev, 0, 'f', 3));
    }
    else
    {
        labelGasDev->setText("—");
    }
}

void WidgetGasTab::onGasSetReference()
{
    QString ps = editGasP->text().trimmed(), ts = editGasT->text().trimmed();
    ps.replace(',', '.');
    ts.replace(',', '.');
    bool okP = false, okT = false;
    const double p = ps.toDouble(&okP), t = ts.toDouble(&okT);
    if(!okP || !okT || p <= 0 || t <= -273.15)
    {
        QMessageBox::warning(this, "Опорное P/T", "Введите давление (ат, > 0) и температуру (°C) при заправке.");
        return;
    }
    calib->setGasReference(p, t, editGasNote->text().trimmed());
    refreshGas();
    emit calibrationChanged();
}

void WidgetGasTab::onGasTakeCurrent()
{
    if(!gasValid)
    {
        QMessageBox::warning(this, "Опорное P/T", "Нет данных давления и температуры.");
        return;
    }
    if(QMessageBox::question(this, "Опорное P/T",
                             QString("Принять текущие P = %1 ат, t = %2 °C как значения при заправке?")
                             .arg(gasP, 0, 'f', 4).arg(gasT, 0, 'f', 2)) != QMessageBox::Yes)
    {
        return;
    }
    QString note = editGasNote->text().trimmed();
    if(note.isEmpty())
    {
        note = QDate::currentDate().toString("dd.MM.yyyy");
    }
    calib->setGasReference(gasP, gasT, note);
    editGasP->setText(QString::number(gasP, 'f', 4));
    editGasT->setText(QString::number(gasT, 'f', 2));
    refreshGas();
    emit calibrationChanged();
}

void WidgetGasTab::onGasReset()
{
    if(QMessageBox::question(this, "Опорное P/T", "Сбросить опорное значение при заправке?") != QMessageBox::Yes)
    {
        return;
    }
    calib->resetGasReference();
    refreshGas();
    emit calibrationChanged();
}

void WidgetGasTab::onGasWindowChanged(int sec)
{
    calib->setGasAverageSec(sec);
    emit gasWindowChanged();
}

int WidgetGasTab::graphSelection() const
{
    return comboGraph->currentIndex();
}
