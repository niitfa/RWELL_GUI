#include "chamberwindow.h"
#include "ui_chamberwindow.h"
#include "uistyle.h"
#include "units.h"
#include "widgetdevicesettings.h"
#include <QApplication>
#include <QPalette>
#include <iostream>
#include <QtMath>
#include "settings.h"
#include "widgetactivitytab.h"
#include "widgetcurrenttab.h"
#include "widgetgastab.h"
#include "widgetsessionstab.h"
#include <QDateTime>
#include <QMessageBox>
#include "widgethalflifetab.h"
#include "widgetvalue.h"
#include <QMetaObject>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QCheckBox>
#include <QSettings>
#include <QLayout>
#include <QSpacerItem>
#include <functional>
#include <algorithm>

// кнопки управления графиком - обычные (серые) кнопки единого стиля (uistyle.h)
#define kLightButtonStyle UiStyle::secondaryButton()

#ifndef APP_VERSION_STR
#define APP_VERSION_STR "dev"
#endif

// 1) ChamberWindow::ChamberWindow(...) int interval = 10
// 2) ChamberWindow::update(...) if(...)
// 3) ChamberWindow::update(...) emul values
// 4) ChamberWindow::update(...) id++ emul


// проверить
// 1) переключение диапазонов, переключение коэффициентов

ChamberWindow::ChamberWindow(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ChamberWindow)
{
    // отступы раскладок - свои, не из темы рабочего стола (иначе в KDE блоки разъезжаются), см. uistyle.h
    UiStyle::applyFixedLayoutStyle();
    ui->setupUi(this);
    // единый вид: поля, списки, галочки, вкладки, кнопки по умолчанию (см. uistyle.h)
    qApp->setStyleSheet(UiStyle::application());
    UiStyle::applyToolTipPalette(); // подсказки - на белом фоне
    calib.load();
    updateWindowTitle();

    setupClient();
    setupSettingsButton();
    setupConnectWidget();

    BqPerCountLow = Settings::get(Settings::Key::BqPerCountLow, Settings::Section::Main).toString().toDouble();
    BqPerCountMedium = Settings::get(Settings::Key::BqPerCountMedium, Settings::Section::Main).toString().toDouble();
    BqPerCountHigh = Settings::get(Settings::Key::BqPerCountHigh, Settings::Section::Main).toString().toDouble();

    //init timer
    timer = new QTimer( this );
    QObject::connect(timer, SIGNAL(timeout()), this, SLOT(update()));
    timer->setSingleShot(false);
    timer->setInterval(50);

    //set readonly
    QPalette greyPalette;
    greyPalette.setColor(QPalette::Base, QColor(235, 235, 235));

    // Init graph
    this->graph = new QGraph(ui->widget_graph);
    // график - в раскладке карточки: следует за её размером (высота карточки меняется при смене вкладки)
    {
        QVBoxLayout* graphLayout = new QVBoxLayout(ui->widget_graph);
        graphLayout->setContentsMargins(6, 6, 6, 6);
        graphLayout->addWidget(this->graph);
    }
    this->graph->setTAxisRange(0, static_cast<double>(this->tGraphRange));
    this->graph->setYAxisRange(this->yGraphMinRange, this->yGraphMaxRange);

    // line edits
    ui->lineEdit_graphVerticalMax->setText(QString::number(this->yGraphMaxRange));
    ui->lineEdit_graphVerticalMin->setText(QString::number(this->yGraphMinRange));
    ui->lineEdit_graphHorizontalRange->setText(QString::number(this->tGraphRange));
    setupGraphButtons();
    ui->lineEdit_BqPerCountLow->setText(QString::number(this->BqPerCountLow)); //  MBq per count!!!
    ui->lineEdit_BqPerCountMedium->setText(QString::number(this->BqPerCountMedium)); //  MBq per count!!!
    ui->lineEdit_BqPerCountHigh->setText(QString::number(this->BqPerCountHigh)); //  MBq per count!!!

    // voltage menu widget
    ui->widget_voltageMenu->setClient(client);
    // activity menu widget
    ui->widget_activityMenu->hide(); // hide widget
    ui->verticalSpacer_activity->changeSize(0,0); // hide widget
    ui->widget_activityMenu->setClient(client);
    // polarity menu widget
    ui->widget_polarityMenu->hide(); // hide widget
    ui->verticalSpacer_polarity->changeSize(0,0); // hide widget
    ui->widget_polarityMenu->setClient(client);
    // sensivity menu widget
    ui->widget_sensivityMenu->setClient(client);
    // save to file widget
    ui->widget_fileMenu->setSession(&this->session);

    // start graph button
    this->graphStarted = 1;
    this->graphButtonStartText = "Возобновить";
    this->graphButtonStopText = "Остановить";
    this->setStopStyle(ui->pushButton_startGraph, graphButtonStopText);

    // noise measurement button
    this->noiseMeasurementStarted = 0;
    this->noiseButtonStartText = "Изм. фона: старт";
    this->noiseButtonStopText = "Изм. фона: стоп";
    this->setStartStyle(ui->pushButton_noiseMeasure, noiseButtonStartText);

    ui->pushButton_noiseReset->setText("Сбросить фон");

    // value widgets
    ui->widget_currentActivity->setHeadText("Активность (без фона), МБк:");
    ui->widget_currentActivityWithNoise->setHeadText("Активность (с фоном), МБк:");
    ui->widget_noiseLowSense->setHeadText("Фон (низкая чувств.), МБк:");
    ui->widget_noiseMediumSense->setHeadText("Фон (средняя чувств.), МБк:");
    ui->widget_noiseHighSense->setHeadText("Фон (высокая чувств.), МБк:");
    ui->widget_voltage->setHeadText("Напряжение, В:");
    ui->widget_pressure->setHeadText("Давление, атм:");
    ui->widget_temperature->setHeadText("Темп., °C:");

    // buttons
    buttonsFont = UiStyle::textFont();

    // check box
    ui->checkBox_noise->setFont(buttonsFont);
    ui->checkBox_noise->setText("Вычесть фон");
    ui->checkBox_noise->setChecked(true);
    ui->checkBox_noise->setToolTip("Вычитать измеренный фон из показаний активности");

    // блок под графиком: вкладки "Активность" и "Ток (сервис)"
    setupMeasurementTabs();
    setupAutoRange();


    // set fonts
    ui->pushButton_resetScales->setFont(buttonsFont);
    ui->pushButton_startGraph->setFont(buttonsFont);
    ui->pushButton_noiseMeasure->setFont(buttonsFont);
    ui->pushButton_noiseReset->setFont(buttonsFont);
    ui->label->setFont(buttonsFont);
    ui->label_2->setFont(buttonsFont);
    ui->label_16->setFont(buttonsFont);
    ui->label_19->setFont(buttonsFont);
    ui->label_3->setFont(buttonsFont);
    ui->label_4->setFont(buttonsFont);
    ui->lineEdit_graphHorizontalRange->setFont(buttonsFont);
    ui->lineEdit_graphVerticalMax->setFont(buttonsFont);
    ui->lineEdit_graphVerticalMin->setFont(buttonsFont);
    ui->lineEdit_BqPerCountLow->setFont(buttonsFont);
    ui->lineEdit_BqPerCountMedium->setFont(buttonsFont);
    ui->lineEdit_BqPerCountHigh->setFont(buttonsFont);

    // bottom label rwell
    QFont rwellFont;
    rwellFont.setFamily("Bounded");
    rwellFont.setPixelSize(40);
    rwellFont.setWeight(80);

    double k = 0.18;
    ui->label_textRWELL->setPixmap(QIcon(":/img/icon_rwell.png").pixmap(QSize(1178 * k, 163 * k)));

    disableMainWindow();
}

ChamberWindow::~ChamberWindow()
{
    delete ui;
    delete client;
    delete graph;
}

void ChamberWindow::show()
{
    this->QDialog::show();
    this->graph->show();
    if(!timer->isActive())
    {
        timer->start();
    }
}

void ChamberWindow::setupClient()
{
    std::string ip = Settings::get(Settings::Key::IP, Settings::Section::Main).toString().toStdString();
    uint16_t port = static_cast<uint16_t>(Settings::get(Settings::Key::Port, Settings::Section::Main).toInt());

    client = new RWELLClient(ip, port);
    client->setIP(ip);
    client->setPort(port);
    client->setVerbose(true);
    // кадр приходит в потоке TCP: обработку и виджеты переносим в GUI-поток
    std::function<void()> msgRecvCallback(std::bind(&ChamberWindow::updateWindowData, this));
    client->setMessageReceivedCallback(msgRecvCallback);
}

void ChamberWindow::setupSettingsButton()
{
    QPushButton* button = ui->pushButton_settings;
    button->setText("");
    button->setStyleSheet(UiStyle::iconButton());

    /* Icon */
    button->setFixedSize(UiStyle::kControlHeight, UiStyle::kControlHeight);
    button->setIcon(QIcon(":/img/button_icon_settings.png"));
    button->setIconSize(QSize(18, 18));
}

void ChamberWindow::setupConnectWidget()
{
    ui->widget_connect->setTCPClient(this->client);
    std::function<void()> enableCallback(std::bind(&ChamberWindow::enableMainWindow, this));
    ui->widget_connect->setConnectionEstablishedCallback(enableCallback);
    std::function<void()> disableCallback(std::bind(&ChamberWindow::disableMainWindow, this));
    ui->widget_connect->setConnectionLostCallback(disableCallback);
    // строка подключения: кнопка 28 пикс. целиком, значок и индикатор на одной линии
    ui->widget_connect->setFixedHeight(UiStyle::kControlHeight + 12);
    if(ui->widget_connect->layout())
    {
        // кнопка связи - по левому краю карточек ниже (x = 29), шестерёнка - по правому (379)
        ui->widget_connect->layout()->setContentsMargins(18, 6, 0, 6);
    }
}

void ChamberWindow::enableMainWindow()
{
    uint8_t en = 1;
    ui->pushButton_noiseReset->setEnabled(en);
    ui->pushButton_startGraph->setEnabled(en);
    ui->pushButton_resetScales->setEnabled(en);
    ui->pushButton_noiseMeasure->setEnabled(en);
    ui->widget_graph->setEnabled(en);
    ui->widget_voltage->setEnabled(en);
    ui->widget_fileMenu->setEnabled(en);
    ui->widget_pressure->setEnabled(en);
    ui->widget_temperature->setEnabled(en);
    ui->widget_voltageMenu->setEnabled(en);
    ui->widget_activityMenu->setEnabled(en);
    ui->widget_polarityMenu->setEnabled(en);
    ui->widget_noiseLowSense->setEnabled(en);
    ui->widget_sensivityMenu->setEnabled(en);
    ui->widget_noiseHighSense->setEnabled(en);
    ui->widget_currentActivity->setEnabled(en);
    ui->widget_noiseMediumSense->setEnabled(en);
    ui->widget_currentActivityWithNoise->setEnabled(en);
    ui->widget_graph->setEnabled(en);
    ui->checkBox_noise->setEnabled(en);
    if(tabs) tabs->setEnabled(en);
    ui->widget_voltageMenu->resetHVState(true); // после подключения ВН включено с уставкой 0
    const int rangeWas = rangeBeforeLoss;
    lastRange = -1;
    avgBuffer.clear();
    if(ui->widget_connect->lastWasReconnect())
    {
        // связь восстановлена автоматически: запись продолжается в тот же файл, фон сохранён.
        // Пока высокое не выйдет на уставку и не пройдёт 30 с - строки журнала помечаются, T½ не набирается
        const qint64 lastMs = lastFrameBeforeLossMs > 0 ? lastFrameBeforeLossMs : ui->widget_connect->lostAtMs();
        const qint64 gapSec = (QDateTime::currentMSecsSinceEpoch() - lastMs) / 1000;
        reconnectSettling = true;
        reconnectReadyTiming = false;
        auto session = ui->widget_fileMenu->getSession();
        if(session)
        {
            session->addLinkEvent(QString("restored after %1 s").arg(gapSec));
        }
        if(gapSec >= 60)
        {
            // вероятно, пропадало питание: прибор остыл
            linkNoteActive = true;
            linkNoteClock.start();
        }
        const bool restoreHV = QSettings().value("Connection/restoreHV", false).toBool();
        const int target = hvTargetBeforeLoss;
        if(restoreHV && target > 0)
        {
            QTimer::singleShot(2000, this, [this, target]() {
                if(client && client->isConnected()) ui->widget_voltageMenu->restoreVoltage(target);
            });
        }
        else if(target > 0)
        {
            QMessageBox* box = new QMessageBox(QMessageBox::Information, "Связь восстановлена",
                QString("Связь с прибором восстановлена после перерыва %1 с.\n"
                        "Высокое напряжение не подано (было −%2 В) - включите его кнопкой «Подать высокое».\n"
                        "Пока высокого нет, строки журнала помечаются как «settling».").arg(gapSec).arg(target),
                QMessageBox::Ok, this);
            box->setAttribute(Qt::WA_DeleteOnClose);
            box->setModal(false);
            box->show();
        }
        if(!(checkAutoRange && checkAutoRange->isChecked()) && rangeWas >= 0 && rangeWas <= 2)
        {
            QTimer::singleShot(1500, this, [this, rangeWas]() {
                if(client && client->isConnected()) client->setSensitivity(static_cast<uint8_t>(rangeWas));
            });
        }
    }

    timer->start();
}

void ChamberWindow::disableMainWindow()
{
    const bool reconnecting = ui->widget_connect->isReconnecting();
    if(reconnecting)
    {
        // запомнить режим до обрыва - восстанавливается после переподключения
        hvTargetBeforeLoss = ui->widget_voltageMenu->targetVoltage();
        lastFrameBeforeLossMs = lastFrameWallMs;
        rangeBeforeLoss = lastRange;
    }
    else
    {
        hvTargetBeforeLoss = 0;
        rangeBeforeLoss = -1;
        reconnectSettling = false;
    }
    uint8_t en = 0;
    ui->pushButton_noiseReset->setEnabled(en);
    ui->pushButton_startGraph->setEnabled(en);
    ui->pushButton_resetScales->setEnabled(en);
    ui->pushButton_noiseMeasure->setEnabled(en);
    ui->widget_graph->setEnabled(en);
    ui->widget_voltage->setEnabled(en);
    ui->widget_fileMenu->setEnabled(en);
    ui->widget_pressure->setEnabled(en);
    ui->widget_temperature->setEnabled(en);
    ui->widget_voltageMenu->setEnabled(en);
    ui->widget_activityMenu->setEnabled(en);
    ui->widget_polarityMenu->setEnabled(en);
    ui->widget_noiseLowSense->setEnabled(en);
    ui->widget_sensivityMenu->setEnabled(en);
    ui->widget_noiseHighSense->setEnabled(en);
    ui->widget_currentActivity->setEnabled(en);
    ui->widget_noiseMediumSense->setEnabled(en);
    ui->widget_currentActivityWithNoise->setEnabled(en);
    ui->checkBox_noise->setEnabled(en);
    if(tabs) tabs->setEnabled(en);
    ui->widget_voltageMenu->abortRegulation("Подгонка прервана: нет связи с прибором");
    if(activityTab) activityTab->stopAll("Замер прерван: нет связи с прибором");
    if(currentTab) currentTab->stopAll("Замер прерван: нет связи с прибором");
    if(halfLifeTab)
    {
        if(reconnecting) halfLifeTab->connectionLost();
        else halfLifeTab->stopAll("Прервано: нет связи с прибором");
    }
    if(reconnecting && activityTab)
    {
        activityTab->setLinkNote("нет связи", true);
    }

    timer->stop();
}

void ChamberWindow::updateWindowData()
{
    // вызывается из потока TCP: только ставим обработку в очередь GUI-потока (не чаще одной в очереди)
    if(!framePending.exchange(true))
    {
        QMetaObject::invokeMethod(this, "onFrameQueued", Qt::QueuedConnection);
    }
}

void ChamberWindow::updateRangeLimits()
{
    // справка под кнопками диапазонов: пределы тока = k * предел насыщения АЦП (с учётом инверсии знака)
    QStringList parts;
    const int order[3] = { 2, 1, 0 }; // широкий, средний, узкий
    for(int r : order)
    {
        const double a = calib.currentPA(r, calib.adcNegLimit());
        const double b = calib.currentPA(r, calib.adcPosLimit());
        const double lo = qMin(a, b), hi = qMax(a, b);
        parts << RWELLCalibration::rangeName(r).toLower() + " " + formatRangeLimits(lo, hi);
    }
    ui->widget_sensivityMenu->setLimitsText("Пределы: " + parts.join(", "));
}

void ChamberWindow::onFrameQueued()
{
    framePending.store(false);
    if(!client)
    {
        return;
    }
    this->id = client->getMessageNum();
    lastFrameWallMs = QDateTime::currentMSecsSinceEpoch();
    this->currDoseRate = client->getADCValue();
    this->currVoltage = qAbs(static_cast<int>(static_cast<int16_t>(client->getHV())));
    this->currPressure = client->getPressure();
    this->currTemperature = client->getTemperature();
    this->sensitivity = client->getBand();
    this->currRawPressure = client->getRawPressure();
    this->currRawTemperature = client->getRawTemperature();

    // версия ПО прибора в заголовке
    const int ma = client->getVersionMajor(), mi = client->getVersionMinor();
    if(ma != fwMajor || mi != fwMinor)
    {
        fwMajor = ma;
        fwMinor = mi;
        updateWindowTitle();
    }

    // смена чувствительности: сбрасываем усреднение, ~1 с после смены точки в замеры не берём
    const int range = this->sensitivity;
    if(range != lastRange)
    {
        lastRange = range;
        rangeClock.restart();
        avgBuffer.clear();
    }
    const bool settling = rangeClock.elapsed() < 1000;
    calib.setActiveRange(range);

    // выше 95 % предела насыщения АЦП (задаётся на вкладке "Ток (сервис)") - перегрузка;
    // при автовыборе - переход на менее чувствительную
    const bool overload = calib.adcOverload(currDoseRate);
    if(labelOverload && labelOverload->isVisible() != overload)
    {
        labelOverload->setVisible(overload);
    }
    autoRange(range, currDoseRate);

    // отсчёты -> ток -> активность
    currentPA = calib.currentPA(range, currDoseRate);
    if(checkAveraging && checkAveraging->isChecked())
    {
        avgBuffer.push_back(currentPA);
        while(avgBuffer.size() > spinAveraging->value())
        {
            avgBuffer.pop_front();
        }
        double sum = 0;
        for(double v : avgBuffer) sum += v;
        shownPA = sum / avgBuffer.size();
    }
    else
    {
        avgBuffer.clear();
        shownPA = currentPA;
    }
    const bool subtract = ui->checkBox_noise->isChecked();
    activityValid = calib.activityMBq(shownPA, subtract, shownMBq);

    // для журнала: без сглаживания, с фоном и без
    double aNoBg = 0, aWithBg = 0;
    calib.activityMBq(currentPA, true, aNoBg);
    calib.activityMBq(currentPA, false, aWithBg);
    this->currentActivity = aNoBg;
    this->currentActivityWithNoise = aWithBg;
    this->BqPerCount = calib.bqPerCountEquivalent(range);
    this->noiseCount = 0;

    // график: точка на каждый кадр
    if(this->graph && this->graphStarted && client->isConnected())
    {
        const double pAt = currPressure / 10000.0, tC = currTemperature / 100.0;
        switch(graphMode)
        {
        case GraphActivity:
            this->graph->update(activityValid ? shownMBq : qQNaN());
            break;
        case GraphCurrent:
        {
            // ток с вычетом фона текущей чувствительности (галочка "Вычесть фон"); больше 1000 пА - в нА
            const double i = shownPA - ((subtract && calib.backgroundMeasured(range)) ? calib.backgroundPA(range) : 0.0);
            const bool needNA = graphCurrentNA ? (qAbs(i) >= 800.0) : (qAbs(i) >= 1000.0);
            if(needNA != graphCurrentNA)
            {
                graphCurrentNA = needNA;
                this->graph->setYLabel("Ток", needNA ? "нА" : "пА");
                ui->label->setText(needNA ? "Мин., нА:" : "Мин., пА:");
                ui->label_2->setText(needNA ? "Макс., нА:" : "Макс., пА:");
                this->graph->clearData();
                QTimer::singleShot(1500, this, SLOT(onAutoCenter()));
            }
            this->graph->update(graphCurrentNA ? i / 1000.0 : i);
            break;
        }
        case GraphPT:
            this->graph->update(RWELLCalibration::ptRatio(pAt, tC));
            break;
        case GraphP:
            this->graph->update(pAt);
            break;
        case GraphT:
            this->graph->update(tC);
            break;
        }
    }

    ui->widget_voltage->setValueText(currVoltage ? "−" + QString::number(currVoltage) : QString("0"));
    ui->widget_pressure->setValueText(QString::number((currPressure) / 10000., 'f', 2) + " / 13.00");
    ui->widget_temperature->setValueText(QString::number((currTemperature) / 100., 'f', 2));
    ui->widget_sensivityMenu->setSensivity(sensitivity);
    updateGas();
    if(gasTab)
    {
        gasTab->onRawFrame(currPressure, currTemperature, currRawPressure, currRawTemperature);
    }

    if(activityTab)
    {
        activityTab->onFrame(range, currentPA, settling || reconnectSettling, activityValid, shownMBq);
    }
    if(currentTab)
    {
        currentTab->onFrame(range, currDoseRate, currentPA);
    }
    updateReconnectSettling();
    if(halfLifeTab && !reconnectSettling)
    {
        halfLifeTab->onFrame(range, currentPA, overload);
    }

    logFileUpdate();
}

void ChamberWindow::updateReconnectSettling()
{
    QString note;
    if(reconnectSettling)
    {
        // установившимся считаем режим, когда высокое на уставке (подгонка закончена) и прошло 30 с
        const int target = ui->widget_voltageMenu->targetVoltage();
        const int meas = ui->widget_voltageMenu->measuredVoltage();
        // подгонка закончена и напряжение близко к уставке (подгонка оставляет погрешность в несколько вольт)
        const bool ready = target > 0 && !ui->widget_voltageMenu->regulationActive() &&
                           qAbs(meas - target) <= qMax(10, target / 10);
        if(!ready)
        {
            reconnectReadyTiming = false;
        }
        else if(!reconnectReadyTiming)
        {
            reconnectReadyTiming = true;
            reconnectReadyClock.start();
        }
        else if(reconnectReadyClock.elapsed() >= 30000)
        {
            reconnectSettling = false;
            reconnectReadyTiming = false;
        }
        if(reconnectSettling)
        {
            note = target > 0 ? "установление после обрыва связи" : "высокое не подано";
        }
    }
    if(linkNoteActive && linkNoteClock.elapsed() >= 15 * 60 * 1000)
    {
        linkNoteActive = false;
    }
    if(note.isEmpty() && linkNoteActive)
    {
        note = "прогрев после перерыва питания";
    }
    if(activityTab) activityTab->setLinkNote(note);
}

void ChamberWindow::updateWindowTitle()
{
    QString fw = (fwMajor > 0 || fwMinor > 0) ? QString("v%1.%2").arg(fwMajor).arg(fwMinor) : QString("н/д");
    this->setWindowTitle(QString("RWELL | GUI v%1 | ПО прибора %2").arg(APP_VERSION_STR).arg(fw));
}

void ChamberWindow::setupGraphButtons()
{
    QPushButton* bCenter = new QPushButton("Автоцентр");
    QPushButton* bIn = new QPushButton("+");
    QPushButton* bOut = new QPushButton("−");
    bCenter->setToolTip("Сигнал за последние 2 с по центру и целиком по высоте");
    bIn->setToolTip("Приблизить по вертикали");
    bOut->setToolTip("Отдалить по вертикали");
    for(QPushButton* b : {bCenter, bIn, bOut})
    {
        b->setFont(buttonsFont);
        b->setFocusPolicy(Qt::NoFocus);
        b->setFixedHeight(30);
        b->setStyleSheet(kLightButtonStyle);
    }
    bIn->setFixedWidth(34);
    bOut->setFixedWidth(34);
    bIn->setStyleSheet(UiStyle::secondaryButton() + "QPushButton { padding: 0px; }");
    bOut->setStyleSheet(UiStyle::secondaryButton() + "QPushButton { padding: 0px; }");
    ui->horizontalLayout_11->insertWidget(2, bCenter);
    ui->horizontalLayout_11->insertWidget(3, bIn);
    ui->horizontalLayout_11->insertWidget(4, bOut);
    QPushButton* bUp = new QPushButton("▲");
    QPushButton* bDown = new QPushButton("▼");
    bUp->setToolTip("Сдвинуть график вверх (шкала вниз)");
    bDown->setToolTip("Сдвинуть график вниз (шкала вверх)");
    for(QPushButton* b : {bUp, bDown})
    {
        b->setFont(buttonsFont);
        b->setFocusPolicy(Qt::NoFocus);
        b->setFixedHeight(30);
        b->setFixedWidth(34);
        b->setStyleSheet(UiStyle::secondaryButton() + "QPushButton { padding: 0px; }");
    }
    ui->horizontalLayout_11->insertWidget(5, bUp);
    ui->horizontalLayout_11->insertWidget(6, bDown);
    connect(bUp, SIGNAL(clicked()), this, SLOT(onShiftUp()));
    connect(bDown, SIGNAL(clicked()), this, SLOT(onShiftDown()));
    // сдвиг вверх-вниз - перетаскиванием графика мышью; кнопки ▲▼ больше не нужны
    bUp->hide();
    bDown->hide();
    connect(this->graph, &QGraph::yRangeChanged, this, [this]() { refreshGraphAxisEdits(); });
    connect(bCenter, SIGNAL(clicked()), this, SLOT(onAutoCenter()));
    connect(bIn, SIGNAL(clicked()), this, SLOT(onZoomIn()));
    connect(bOut, SIGNAL(clicked()), this, SLOT(onZoomOut()));

    // скользящее среднее (только для показа)
    checkAveraging = new QCheckBox("Усреднение, точек:");
    checkAveraging->setFont(buttonsFont);
    checkAveraging->setToolTip("Скользящее среднее для показа и графика; замеры и журнал считаются без него");
    spinAveraging = new QSpinBox();
    spinAveraging->setRange(2, 2000);
    spinAveraging->setValue(20);
    spinAveraging->setFont(buttonsFont);
    const int idx = ui->horizontalLayout_11->indexOf(ui->checkBox_noise);
    ui->horizontalLayout_11->insertWidget(idx + 1, checkAveraging);
    ui->horizontalLayout_11->insertWidget(idx + 2, spinAveraging);
    connect(checkAveraging, SIGNAL(toggled(bool)), this, SLOT(onAveragingChanged()));

    // предупреждение о выходе сигнала за границу АЦП
    labelOverload = new QLabel("⚠ Перегрузка АЦП");
    labelOverload->setFont(buttonsFont);
    labelOverload->setStyleSheet("QLabel { color: white; background-color: rgb(210,50,40); border-radius: 6px; padding: 0px 10px; }");
    labelOverload->setToolTip("Код АЦП выше 95 % предела насыщения: показания неверны. Переключите на более широкий диапазон.");
    labelOverload->setFixedHeight(30);
    labelOverload->hide();
    // вторая строка над графиком: предупреждение слева, шкала (мин., макс., t) справа -
    // так верхняя строка короче и окно можно сужать
    QHBoxLayout* row2 = new QHBoxLayout();
    row2->setSpacing(6);
    row2->addWidget(labelOverload);
    row2->addStretch(1);
    for(QWidget* x : QList<QWidget*>{ui->label, ui->lineEdit_graphVerticalMin, ui->label_2,
                                     ui->lineEdit_graphVerticalMax, ui->label_16, ui->lineEdit_graphHorizontalRange})
    {
        ui->horizontalLayout_11->removeWidget(x);
        row2->addWidget(x);
    }
    ui->horizontalLayout_11->setSpacing(6);
    ui->verticalLayout_5->insertLayout(1, row2);
    scaleRow2 = row2;
    ui->horizontalSpacer_5->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed); // правый край - по краю графика
    QTimer::singleShot(0, this, [this]() { placeScaleFields(); });
    // обе строки над графиком - один шрифт и одна высота (30 пикс.) у кнопок, полей, галочек и подписей;
    // подписи шкалы - по тексту (в .ui были фиксированные 80 пикс., «Макс., МБк:» обрезалась)
    for(QLayout* l : QList<QLayout*>{ ui->horizontalLayout_11, row2 })
    {
        for(int i = 0; i < l->count(); i++)
        {
            QWidget* w = l->itemAt(i)->widget();
            if(!w) continue;
            w->setFont(UiStyle::textFont()); // buttonsFont здесь ещё не задан (setupGraphButtons вызывается раньше)
            if(qobject_cast<QLabel*>(w) && w != labelOverload)
            {
                w->setMinimumWidth(0);
                w->setMaximumWidth(QWIDGETSIZE_MAX);
                w->setFixedHeight(30);
                static_cast<QLabel*>(w)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            }
            else if(qobject_cast<QLineEdit*>(w) || qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QCheckBox*>(w))
            {
                w->setFixedHeight(30);
            }
            else if(QPushButton* b = qobject_cast<QPushButton*>(w))
            {
                b->setMinimumHeight(30);
                b->setMaximumHeight(30);
            }
        }
    }
    row2->setSpacing(6);
    connect(spinAveraging, SIGNAL(valueChanged(int)), this, SLOT(onAveragingChanged()));
}

void ChamberWindow::setupMeasurementTabs()
{
    // старый блок (кнопки фона, Бк/отсч., значения активности и фона) заменяется вкладками
    for(QWidget* w : QList<QWidget*>{ui->pushButton_noiseMeasure, ui->pushButton_noiseReset,
                                     ui->label_19, ui->label_4, ui->label_3,
                                     ui->lineEdit_BqPerCountLow, ui->lineEdit_BqPerCountMedium, ui->lineEdit_BqPerCountHigh,
                                     ui->widget_currentActivity, ui->widget_currentActivityWithNoise,
                                     ui->widget_noiseLowSense, ui->widget_noiseMediumSense, ui->widget_noiseHighSense})
    {
        w->hide();
    }

    tabs = new QTabWidget();
    tabs->setFont(buttonsFont);
    activityTab = new WidgetActivityTab(&calib);
    // текущая активность - крупно в левой колонке, на месте старого блока активности
    ui->horizontalLayout_activity->insertWidget(0, activityTab->activityPanel());
    ui->horizontalLayout_activity->setContentsMargins(18, 4, 18, 8); // края - как у карточек блоков ниже (x = 29, ширина 350)
    currentTab = new WidgetCurrentTab(&calib);
    // страницы - в областях прокрутки: на узком окне появляется прокрутка, окно не распирает
    auto scrolled = [](QWidget* page) {
        QScrollArea* sa = new QScrollArea();
        // страница не сжимается уже своей естественной ширины - вместо этого прокрутка
        if(page->layout())
        {
            page->layout()->setSizeConstraint(QLayout::SetMinimumSize);
        }
        sa->setWidget(page);
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        // по высоте страница помещается целиком (высота задаётся после вёрстки, fitTabs) - вертикальной прокрутки нет
        sa->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sa->setStyleSheet("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }");
        return sa;
    };
    tabs->addTab(scrolled(activityTab), "Активность");
    // определение нуклида по периоду полураспада - для пользователя, сразу после «Активности»
    halfLifeTab = new WidgetHalfLifeTab(&calib);
    tabs->addTab(scrolled(halfLifeTab), "Нуклид по T½");
    connect(halfLifeTab, &WidgetHalfLifeTab::nuclideChosen, this, [this](const QString& name) {
        activityTab->selectNuclideByName(name);
        tabs->setCurrentIndex(0);
    });
    tabs->addTab(scrolled(currentTab), "Ток (сервис)");
    gasTab = new WidgetGasTab(&calib);
    tabs->addTab(scrolled(gasTab), "Газ (сервис)");
    // просмотр сохранённых журналов (Рабочий стол/RWELL_SESSIONS)
    tabs->addTab(scrolled(new WidgetSessionsTab()), "Сессии (сервис)");
    tabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed); // высота - по содержимому, остальное - графику
    // поля шкалы графика шире: числа вида 0.004397 не обрезаются
    ui->lineEdit_graphVerticalMin->setMinimumWidth(90);
    ui->lineEdit_graphVerticalMax->setMinimumWidth(90);
    ui->lineEdit_graphVerticalMin->setMaximumWidth(110);
    ui->lineEdit_graphVerticalMax->setMaximumWidth(110);
    // единый стиль с остальными блоками окна: рамка 1 px, скругление 10 px, те же серые фоны
    tabs->setStyleSheet(QString()); // вкладки, поля и кнопки внутри - общий стиль приложения (uistyle.h)
    // вкладки - сразу под графиком
    int graphRow = ui->verticalLayout_5->count();
    for(int i = 0; i < ui->verticalLayout_5->count(); i++)
    {
        if(ui->verticalLayout_5->itemAt(i)->layout() == ui->horizontalLayout_12)
        {
            graphRow = i + 1;
            break;
        }
    }
    ui->verticalLayout_5->insertWidget(graphRow, tabs);
    // высота вкладок - по открытой странице (после применения стилей; до показа размеры неточные):
    // на «Активности» строк мало - остальное место отдаётся графику
    auto fitTabs = [this]() {
        for(int i = 0; i < tabs->count(); i++)
        {
            if(QScrollArea* sa = qobject_cast<QScrollArea*>(tabs->widget(i)))
            {
                const bool cur = (i == tabs->currentIndex());
                sa->widget()->adjustSize();
                sa->setMinimumHeight(cur ? sa->widget()->sizeHint().height() + 2 : 0);
                sa->setSizePolicy(QSizePolicy::Preferred, cur ? QSizePolicy::Preferred : QSizePolicy::Ignored);
            }
        }
        // минимальная высота QTabWidget = открытая страница + полоса вкладок (sizeHint берёт самую высокую)
        tabs->setFixedHeight(tabs->minimumSizeHint().height());
    };
    connect(tabs, &QTabWidget::currentChanged, this, [fitTabs]() { fitTabs(); });
    QTimer::singleShot(0, this, fitTabs);

    // P/T рядом с давлением и температурой: отклонение от значения при заправке
    widgetGas = new WidgetValue();
    widgetGas->setHeadText("P/T от заправки, %:");
    widgetGas->setValueText("—");
    widgetGas->setToolTip("Масса газа в камере ~ P/T. Отклонение усреднённого P/T от значения при заправке (задаётся на вкладке «Газ (сервис)»)");
    // плитки в один ряд: напряжение, давление, температура, P/T
    ui->gridLayout->removeWidget(ui->widget_pressure);
    ui->gridLayout->removeWidget(ui->widget_temperature);
    ui->gridLayout->addWidget(ui->widget_pressure, 0, 1);
    ui->gridLayout->addWidget(ui->widget_temperature, 0, 2);
    ui->gridLayout->addWidget(widgetGas, 0, 3);
    gasClock.start();
    connect(tabs, SIGNAL(currentChanged(int)), this, SLOT(onTabChanged(int)));
    connect(gasTab, SIGNAL(graphSelectionChanged(int)), this, SLOT(onGasGraphChanged(int)));
    connect(currentTab, SIGNAL(calibrationChanged()), activityTab, SLOT(refreshBackground()));
    connect(activityTab, SIGNAL(backgroundChanged()), currentTab, SLOT(refreshTable()));
    connect(gasTab, SIGNAL(gasWindowChanged()), this, SLOT(onAveragingChanged()));
    connect(currentTab, SIGNAL(timesChanged()), activityTab, SLOT(refreshTimes()));
    // редко меняемые параметры измерения - в окне настроек (раздел «Измерение»)
    deviceSettings = new WidgetDeviceSettings(&calib);
    settingsWindow->addSection(deviceSettings);
    connect(deviceSettings, SIGNAL(timesChanged()), activityTab, SLOT(refreshTimes()));
    connect(deviceSettings, SIGNAL(calibrationChanged()), currentTab, SLOT(refreshTable()));
    connect(deviceSettings, SIGNAL(calibrationChanged()), activityTab, SLOT(refreshBackground()));
    // пределы диапазонов - для справки, пересчёт раз в секунду (k и пределы АЦП меняются в настройках)
    QTimer* limitsTimer = new QTimer(this);
    connect(limitsTimer, &QTimer::timeout, this, &ChamberWindow::updateRangeLimits);
    limitsTimer->start(1000);
    updateRangeLimits();
    connect(currentTab, &WidgetCurrentTab::calibrationChanged, this, [fitTabs]() { QTimer::singleShot(0, fitTabs); });
    // замер фона сам переключает чувствительность; ручное переключение на это время блокируется
    connect(activityTab, &WidgetActivityTab::requestRange, this, [this](int range) {
        if(client)
        {
            client->setSensitivity(static_cast<uint8_t>(range));
        }
    });
    connect(activityTab, &WidgetActivityTab::backgroundBusy, this, [this](bool busy) {
        ui->widget_sensivityMenu->setEnabled(!busy);
    });
    // замер фона на вкладке «Ток» по отмеченным диапазонам - тоже сам переключает диапазон
    connect(currentTab, &WidgetCurrentTab::requestRange, this, [this](int range) {
        if(client)
        {
            client->setSensitivity(static_cast<uint8_t>(range));
        }
    });
    connect(currentTab, &WidgetCurrentTab::backgroundBusy, this, [this](bool busy) {
        ui->widget_sensivityMenu->setEnabled(!busy);
    });

    // график занимает всю свободную высоту (не меньше 300 пикс.); "Сброс масштаба" не нужен (автоцентр, +, -)
    ui->widget_graph->setMinimumHeight(300);
    ui->widget_graph->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // распорки исходной вёрстки: справа от графика (20 пикс.) и над панелью кнопок - убираем,
    // правый край графика совпадает с вкладками и плитками
    ui->verticalSpacer_8->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    ui->verticalSpacer_6->changeSize(0, 4, QSizePolicy::Fixed, QSizePolicy::Fixed);
    for(int i = 0; i < ui->verticalLayout_5->count(); i++)
    {
        ui->verticalLayout_5->setStretch(i, ui->verticalLayout_5->itemAt(i)->layout() == ui->horizontalLayout_12 ? 1 : 0);
    }
    ui->verticalLayout_5->setSpacing(8);
    // строка старых кнопок фона (скрыта) - её распорки давали лишние 20 пикс. между вкладками и плитками
    ui->horizontalSpacer_8->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui->horizontalSpacer_9->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui->verticalLayout_5->removeItem(ui->horizontalLayout_10);
    // ширина левой колонки - постоянная (386 пикс.): карточки слева одной ширины, край не плавает от содержимого
    ui->horizontalSpacer->changeSize(386, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui->verticalSpacer_3->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed); // давал 20 пикс. справа от шестерёнки
    ui->horizontalLayout_5->setContentsMargins(0, 0, 18, 0);
    ui->horizontalLayout_5->setSpacing(0);
    activityTab->activityPanel()->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    // распорки справа от блоков (5 пикс. + отступ) делали блоки уже карточки активности
    for(QSpacerItem* sp : {ui->verticalSpacer_2, ui->verticalSpacer_4, ui->verticalSpacer_5})
    {
        sp->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    }
    for(QBoxLayout* l : {ui->horizontalLayout_voltage, ui->horizontalLayout_polarity, ui->horizontalLayout_sensivity,
                         ui->horizontalLayout_file, ui->horizontalLayout_activity})
    {
        l->setSpacing(0);
    }
    // график - карточкой, как остальные блоки
    ui->widget_graph->setAttribute(Qt::WA_StyledBackground, true);
    ui->widget_graph->setStyleSheet("QWidget#widget_graph { background-color: rgb(250,250,250); border: 1px solid rgb(205,205,205); border-radius: 10px; }");
    // распорка под плитками в исходной вёрстке шириной 750 пикс. задавала минимальную ширину окна
    ui->horizontalSpacer_2->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Minimum);
    ui->horizontalLayout->invalidate();

    // плитки внизу компактные: меньше шрифт и высота, место отдаём графику
    for(WidgetValue* v : QList<WidgetValue*>{ui->widget_voltage, ui->widget_pressure, ui->widget_temperature, widgetGas})
    {
        QLabel* head = v->findChild<QLabel*>("label_head");
        QLabel* value = v->findChild<QLabel*>("label_value");
        if(head)
        {
            QFont f = head->font();
            f.setPixelSize(13);
            head->setFont(f);
        }
        if(value)
        {
            QFont f = value->font();
            f.setPixelSize(22);
            value->setFont(f);
        }
        // внутренние распорки плитки (30 и 40 пикс.) задают лишнюю высоту - обнуляем,
        // высота плитки определяется шрифтами (не обрезается при другом масштабе шрифтов)
        std::function<void(QLayout*)> shrink = [&shrink](QLayout* l) {
            if(!l) return;
            for(int i = 0; i < l->count(); i++)
            {
                QLayoutItem* it = l->itemAt(i);
                if(QSpacerItem* sp = it->spacerItem())
                {
                    if(sp->sizeHint().height() > 0)
                    {
                        sp->changeSize(sp->sizeHint().width(), 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
                    }
                }
                else if(it->layout())
                {
                    shrink(it->layout());
                }
                else if(it->widget() && it->widget()->layout())
                {
                    shrink(it->widget()->layout());
                }
            }
        };
        shrink(v->layout());
        if(QWidget* frame = v->findChild<QWidget*>("frame_border"))
        {
            shrink(frame->layout());
        }
        v->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        // внешние поля плитки 9 пикс. сдвигали рамку внутрь: края плиток - по краям графика и вкладок
        v->layout()->setContentsMargins(0, 0, 0, 0);
        v->layout()->invalidate();
    }
    // в исходной вёрстке рядом с плитками распорка минимальной высоты 260 - убираем
    ui->verticalSpacer_7->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui->gridLayout->setHorizontalSpacing(10);
    ui->gridLayout->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_widgetsValue->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_13->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout->setSpacing(0);
    // промежутки по вертикали справа одинаковые: график - вкладки - плитки по 8 пикс.
    ui->verticalLayout_widgetsValue->setSpacing(0);
    ui->verticalLayout->setSpacing(8);
    ui->horizontalSpacer_3->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    ui->horizontalLayout->invalidate();
    ui->pushButton_resetScales->hide();
}

void ChamberWindow::refreshGraphAxisEdits()
{
    ui->lineEdit_graphVerticalMin->setText(QString::number(this->graph->getYMin(), 'g', 4));
    ui->lineEdit_graphVerticalMax->setText(QString::number(this->graph->getYMax(), 'g', 4));
}

void ChamberWindow::onAutoCenter()
{
    const double minHalf = qMax(1e-6, 0.002 * qAbs(this->graph->back()));
    if(this->graph->autoCenter(2.0, minHalf))
    {
        refreshGraphAxisEdits();
    }
}

void ChamberWindow::onZoomIn()
{
    this->graph->zoomY(0.5);
    refreshGraphAxisEdits();
}

void ChamberWindow::onShiftUp()
{
    // линия поднимается - шкала уходит вниз
    this->graph->shiftY(-0.25);
    refreshGraphAxisEdits();
}

void ChamberWindow::onShiftDown()
{
    this->graph->shiftY(0.25);
    refreshGraphAxisEdits();
}

void ChamberWindow::onZoomOut()
{
    this->graph->zoomY(2.0);
    refreshGraphAxisEdits();
}

void ChamberWindow::onTabChanged(int index)
{
    QWidget* page = tabs->widget(index);
    if(QScrollArea* sa = qobject_cast<QScrollArea*>(page)) page = sa->widget();
    if(page == activityTab)
    {
        setGraphMode(GraphActivity);
    }
    else if(page == currentTab)
    {
        setGraphMode(GraphCurrent);
    }
    else if(page == gasTab)
    {
        onGasGraphChanged(gasTab->graphSelection());
    }
}

void ChamberWindow::onGasGraphChanged(int selection)
{
    QScrollArea* sa = qobject_cast<QScrollArea*>(tabs->currentWidget());
    if(!sa || sa->widget() != gasTab)
    {
        return;
    }
    setGraphMode(selection == 1 ? GraphP : (selection == 2 ? GraphT : GraphPT));
}

void ChamberWindow::setGraphMode(GraphMode mode)
{
    if(mode == graphMode)
    {
        return;
    }
    graphMode = mode;
    switch(mode)
    {
    case GraphActivity: this->graph->setYLabel("Активность", "МБк"); break;
    case GraphCurrent:  this->graph->setYLabel("Ток", "пА"); graphCurrentNA = false; break;
    case GraphPT:       this->graph->setYLabel("P/T", "ат/К"); break;
    case GraphP:        this->graph->setYLabel("Давление", "ат"); break;
    case GraphT:        this->graph->setYLabel("Температура", "°C"); break;
    }
    // вычитание фона имеет смысл только для активности и тока
    ui->checkBox_noise->setVisible(mode == GraphActivity || mode == GraphCurrent);
    const QString u = (mode == GraphActivity) ? "МБк" : (mode == GraphCurrent) ? "пА"
                    : (mode == GraphPT) ? "ат/К" : (mode == GraphP) ? "ат" : "°C";
    ui->label->setText("Мин., " + u + ":");
    ui->label_2->setText("Макс., " + u + ":");
    // величина и масштаб другие - один раз подгоняем шкалу, когда наберутся точки
    this->graph->clearData();
    QTimer::singleShot(1500, this, SLOT(onAutoCenter()));
}

void ChamberWindow::setupAutoRange()
{
    checkAutoRange = new QCheckBox("Автовыбор диапазона (для активности)");
    checkAutoRange->setFont(buttonsFont);
    checkAutoRange->setToolTip("Выше 95 % предела насыщения АЦП - переход на более широкий диапазон; когда сигнал уместится "
                               "в более узком (меньше 50 % предела) 3 с подряд - переход на него.\n"
                               "Во время определения нуклида по T½ действует своя галочка на той вкладке, "
                               "во время замера фона диапазоны переключает сам замер.");
    QSettings st;
    checkAutoRange->setChecked(st.value("Calibration/autoRange", true).toBool());
    connect(checkAutoRange, &QCheckBox::toggled, this, [this](bool on) {
        QSettings s;
        s.setValue("Calibration/autoRange", on);
        autoLowTiming = false;
        autoRequested = -1;
    });
    if(QVBoxLayout* l = ui->widget_sensivityMenu->findChild<QVBoxLayout*>("verticalLayout_borderExternal"))
    {
        l->addWidget(checkAutoRange);
    }
    // ручной выбор чувствительности выключает автовыбор
    for(const char* name : {"pushButton_sensivityLow", "pushButton_sensivityMedium", "pushButton_sensivityHigh"})
    {
        if(QPushButton* b = ui->widget_sensivityMenu->findChild<QPushButton*>(name))
        {
            connect(b, &QPushButton::clicked, this, [this]() { checkAutoRange->setChecked(false); });
        }
    }
}

void ChamberWindow::autoRange(int range, int code)
{
    // коды чувствительности: High = 0 (самая чувствительная), Medium = 1, Low = 2
    // во время определения нуклида по T½ - своя галочка автовыбора на вкладке «Нуклид по T½»
    const bool wanted = (halfLifeTab && halfLifeTab->isRunning()) ? halfLifeTab->autoRangeEnabled()
                                                                  : (checkAutoRange && checkAutoRange->isChecked());
    if(!wanted || !client)
    {
        return;
    }
    if((activityTab && activityTab->isBackgroundRunning()) || (currentTab && currentTab->isBackgroundRunning()))
    {
        autoLowTiming = false;     // замер фона сам переключает чувствительности
        return;
    }
    if(autoRequested >= 0)
    {
        if(range == autoRequested)
        {
            autoRequested = -1;    // прибор переключился
        }
        else if(rangeClock.elapsed() < 3000)
        {
            return;                // ждём переключения
        }
        else
        {
            autoRequested = -1;
        }
    }
    if(rangeClock.elapsed() < 2000 || range < 0 || range > 2)
    {
        return;                    // после переключения сигнал ещё не успокоился
    }
    const double frac = calib.adcFraction(code);   // доля предела насыщения своего знака
    if(frac >= 0.95 && range < 2)
    {
        autoRequested = range + 1;
        autoLowTiming = false;
        client->setSensitivity(static_cast<uint8_t>(autoRequested));
        return;
    }
    if(range > 0)
    {
        // код на более чувствительной: ток тот же, цена отсчёта меньше
        const double kCur = calib.k(range), kNext = calib.k(range - 1);
        const double ratio = (kCur > 0 && kNext > 0 && kCur != kNext) ? kCur / kNext : 10.0;
        if(calib.adcFraction(code * ratio) < calib.autoDownFraction())
        {
            if(!autoLowTiming)
            {
                autoLowTiming = true;
                autoLowClock.start();
            }
            else if(autoLowClock.elapsed() >= 3000)
            {
                autoLowTiming = false;
                autoRequested = range - 1;
                client->setSensitivity(static_cast<uint8_t>(autoRequested));
            }
            return;
        }
    }
    autoLowTiming = false;
}

void ChamberWindow::updateGas()
{
    // давление в ат (как в окне: /10000), температура в °C (/100)
    const qint64 now = gasClock.elapsed();
    const double p = currPressure / 10000.0, t = currTemperature / 100.0;
    const int dt = static_cast<int>(now - gasLastMs);
    gasLastMs = now;
    // явно неверные значения датчика не берём
    bool reject = !(p > 0.1 && p < 50.0 && t > -40.0 && t < 100.0);
    // одиночные выбросы относительно медианы окна не берём; если "выброс" держится дольше 5 с - это реальное изменение
    if(!reject && gasBuffer.size() >= 10)
    {
        QVector<double> ps, ts;
        for(const GasSample& g : gasBuffer) { ps << g.p; ts << g.t; }
        std::sort(ps.begin(), ps.end());
        std::sort(ts.begin(), ts.end());
        const double mp = ps[ps.size() / 2], mt = ts[ts.size() / 2];
        reject = qAbs(p - mp) > qMax(0.05, 0.01 * mp) || qAbs(t - mt) > 2.0;
    }
    if(reject)
    {
        gasRejectedMs += dt;
        if(gasRejectedMs > 5000 && p > 0.1 && p < 50.0 && t > -40.0 && t < 100.0)
        {
            gasBuffer.clear();   // значение устойчиво изменилось - начинаем усреднение заново
            gasRejectedMs = 0;
            reject = false;
        }
    }
    else
    {
        gasRejectedMs = 0;
    }
    if(!reject)
    {
        gasBuffer.push_back({now, p, t});
    }
    if(gasBuffer.isEmpty())
    {
        return;
    }
    const qint64 window = static_cast<qint64>(calib.gasAverageSec()) * 1000;
    while(gasBuffer.size() > 1 && gasBuffer.first().ms < now - window)
    {
        gasBuffer.pop_front();
    }
    double sp = 0, st = 0;
    for(const GasSample& g : gasBuffer)
    {
        sp += g.p;
        st += g.t;
    }
    gasP = sp / gasBuffer.size();
    gasT = st / gasBuffer.size();
    gasValid = gasP > 0;
    const double spanSec = (gasBuffer.last().ms - gasBuffer.first().ms) / 1000.0;
    if(gasTab)
    {
        gasTab->onGas(gasValid, gasP, gasT, spanSec);
    }
    if(gasValid && calib.gasReferenceSet() && calib.gasRefPT() > 0)
    {
        gasDevPercent = (RWELLCalibration::ptRatio(gasP, gasT) / calib.gasRefPT() - 1.0) * 100.0;
        widgetGas->setValueText(QString("%1%2").arg(gasDevPercent >= 0 ? "+" : "").arg(gasDevPercent, 0, 'f', 3));
    }
    else
    {
        gasDevPercent = 0;
        widgetGas->setValueText(gasValid ? QString("нет опорного") : QString("—"));
    }
}

void ChamberWindow::onAveragingChanged()
{
    avgBuffer.clear();
}

void ChamberWindow::closeEvent(QCloseEvent *event)
{
    QDialog::closeEvent(event);
    // my code
    this->ChamberWindow::disconnect();

}
void ChamberWindow::placeScaleFields()
{
    // шкала (мин., макс., t) - в одной строке с кнопками, если помещается по ширине графика,
    // иначе - второй строкой справа (окно можно сузить)
    if(!scaleRow2)
    {
        return;
    }
    const QList<QWidget*> scale{ ui->label, ui->lineEdit_graphVerticalMin, ui->label_2,
                                 ui->lineEdit_graphVerticalMax, ui->label_16, ui->lineEdit_graphHorizontalRange };
    int need = 40 + 30; // промежуток между кнопками и шкалой и запас - строка не должна расширять окно
    for(QLayout* l : QList<QLayout*>{ ui->horizontalLayout_11 })
    {
        for(int i = 0; i < l->count(); i++)
        {
            QWidget* w = l->itemAt(i)->widget();
            if(w && w->isVisibleTo(this) && !scale.contains(w)) need += w->sizeHint().width() + 6;
        }
    }
    for(QWidget* w : scale) need += w->sizeHint().width() + 6;
    const bool one = need <= ui->widget_graph->width();
    if(one == scaleInRow1)
    {
        return;
    }
    scaleInRow1 = one;
    for(QWidget* w : scale)
    {
        ui->horizontalLayout_11->removeWidget(w);
        scaleRow2->removeWidget(w);
        if(one) ui->horizontalLayout_11->insertWidget(ui->horizontalLayout_11->count() - 1, w); // перед правой распоркой
        else scaleRow2->addWidget(w);
    }
}

void ChamberWindow::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    placeScaleFields();
    // my code
    show();
}

void ChamberWindow::update()
{
    if(client && client->isConnected())
    {
        // точки на график добавляются по приходу кадров (onFrameQueued)
    }
}

void ChamberWindow::on_pushButton_startGraph_clicked()
{
    if(this->graphStarted)
    {
        if(this->graph)
        {
            this->graph->setEnabled(false);
            this->setStartStyle(ui->pushButton_startGraph, graphButtonStartText);
        }
    }
    else
    {
        if(this->graph)
        {
            this->graph->setEnabled(true);
            this->setStopStyle(ui->pushButton_startGraph, graphButtonStopText);
        }
    }
    this->graphStarted = !this->graphStarted;
}

void ChamberWindow::on_lineEdit_graphHorizontalRange_editingFinished()
{
    double tRange = ui->lineEdit_graphHorizontalRange->text().toDouble();
    if(tRange > 0)
    {
        this->graph->setEnabled(false);
        this->graph->setTAxisRange(0, tRange);
    }
    else
    {
         ui->lineEdit_graphHorizontalRange->setText(
                     QString::fromStdString(std::to_string(this->graph->getTimeRange()))
                     );
    }
}

void ChamberWindow::on_lineEdit_graphVerticalMin_editingFinished()
{
    double min = ui->lineEdit_graphVerticalMin->text().toDouble();
    double currMax = this->graph->getYMax();
    if(min < currMax)
    {
        this->graph->setYAxisRange(min, currMax);
    }
    else
    {
        int currMinInt = static_cast<int>(this->graph->getYMin());
        ui->lineEdit_graphVerticalMin->setText(
                    QString::fromStdString(std::to_string(currMinInt))
                    );
    }
}

void ChamberWindow::on_lineEdit_graphVerticalMax_editingFinished()
{
    double max = ui->lineEdit_graphVerticalMax->text().toDouble();
    double currMin = this->graph->getYMin();
    if(max > currMin)
    {
        this->graph->setYAxisRange(currMin, max);
    }
    else
    {
        int currMaxInt = static_cast<int>(this->graph->getYMax());
        ui->lineEdit_graphVerticalMax->setText(
                    QString::fromStdString(std::to_string(currMaxInt))
                    );
    }
}

void ChamberWindow::on_pushButton_resetScales_clicked()
{
    this->graph->setYAxisRange(this->yGraphMinRange, this->yGraphMaxRange);
    ui->lineEdit_graphVerticalMax->setText(QString::fromStdString(std::to_string(static_cast<int>(this->yGraphMaxRange))));
    ui->lineEdit_graphVerticalMin->setText(QString::fromStdString(std::to_string(static_cast<int>(this->yGraphMinRange))));
}

void ChamberWindow::setStartStyle(QPushButton * button, QString text)
{
    QIcon icon(":/img/button_icon_start.png");
    int iconSize = 14;
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize,iconSize));
    button->setFont(buttonsFont);
    button->setText(text);

    button->setStyleSheet(UiStyle::primaryButton());
    button->setFocusPolicy( Qt::FocusPolicy::NoFocus );
}

void ChamberWindow::setStopStyle(QPushButton * button, QString text)
{
    QIcon icon(":/img/button_icon_pause.png");
    int iconSize = 24;
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize,iconSize));
    button->setFont(buttonsFont);
    button->setText(text);

    button->setStyleSheet(UiStyle::primaryButton());
    button->setFocusPolicy( Qt::FocusPolicy::NoFocus );
}

void ChamberWindow::noiseUpdate(int noiseCount)
{
    if(this->noiseMeasurementStarted)
    {
        this->averageCalulator.add(static_cast<double>(noiseCount));
        if(this->sensitivity == static_cast<uint8_t>(RWELLSensitivity::High))
        {
            this->noiseCount_highSense = static_cast<int>(this->averageCalulator.getAverage());
        }
        if(this->sensitivity == static_cast<uint8_t>(RWELLSensitivity::Medium))
        {
            this->noiseCount_mediumSense = static_cast<int>(this->averageCalulator.getAverage());
        }
        if(this->sensitivity == static_cast<uint8_t>(RWELLSensitivity::Low))
        {
            this->noiseCount_lowSense = static_cast<int>(this->averageCalulator.getAverage());
        }
    }
}

void ChamberWindow::logFileUpdate()
{
    auto session = ui->widget_fileMenu->getSession();
    session->setID(this->id);
    double bgMBq = 0;
    if(calib.backgroundMeasured(this->sensitivity))
    {
        calib.activityMBq(calib.backgroundPA(this->sensitivity), false, bgMBq);
    }
    session->setNoiseMBq(bgMBq);
    session->setBqPerCount(this->BqPerCount);
    session->setRawActivityCount(this->currDoseRate);
    session->setRawActivityMBq(this->currentActivityWithNoise);
    session->setNoiselessActivityMBq(this->currentActivity);
    session->setSensitivity(this->sensitivity);
    session->setVoltage(this->currVoltage);
    session->setPressure(this->currPressure / 10000.);
    session->setTemperature(this->currTemperature / 100.);
    session->setRawPressure(this->currRawPressure);
    session->setRawTemperature(this->currRawTemperature );
    session->setOverload(calib.adcOverload(this->currDoseRate));
    session->setCalibration(this->currentPA,
                            calib.backgroundMeasured(this->sensitivity) ? calib.backgroundPA(this->sensitivity) : 0.0,
                            calib.k(this->sensitivity),
                            calib.currentNuclideName(),
                            calib.currentS(),
                            ui->widget_voltageMenu->targetVoltage());
    session->setLink(reconnectSettling ? "settling" : "ok");
    session->setGas(gasValid ? RWELLCalibration::ptRatio(gasP, gasT) : 0.0,
                    (gasValid && calib.gasReferenceSet()) ? gasDevPercent : 0.0);
    ui->widget_fileMenu->update(this->id);
}

void ChamberWindow::on_pushButton_noiseMeasure_clicked()
{
    if(this->noiseMeasurementStarted)
    {
        // stop action
        this->ui->pushButton_noiseReset->setEnabled(1);
        // start style
        setStartStyle(ui->pushButton_noiseMeasure, noiseButtonStartText);
        this->noiseMeasurementStarted = 0;
    }
    else
    {
        // start action
        this->averageCalulator.reset();
        this->ui->pushButton_noiseReset->setDisabled(1);
        // stop style
        setStopStyle(ui->pushButton_noiseMeasure, noiseButtonStopText);
        this->noiseMeasurementStarted = 1;
    }

}

void ChamberWindow::on_pushButton_noiseReset_clicked()
{
    this->noiseCount_highSense = 0;
    this->noiseCount_lowSense = 0;
}

void ChamberWindow::on_lineEdit_BqPerCountLow_editingFinished()
{
    double val = ui->lineEdit_BqPerCountLow->text().toDouble();
    if(val != 0.)
    {
        Settings::set(Settings::Key::BqPerCountLow, Settings::Section::Main) =
                ui->lineEdit_BqPerCountLow->text();
        this->BqPerCountLow = val;
    }
}

void ChamberWindow::on_lineEdit_BqPerCountHigh_editingFinished()
{
    double val = ui->lineEdit_BqPerCountHigh->text().toDouble();
    if(val != 0.)
    {
        Settings::set(Settings::Key::BqPerCountHigh, Settings::Section::Main) =
                ui->lineEdit_BqPerCountHigh->text();
        this->BqPerCountHigh = val;
    }
}

void ChamberWindow::on_lineEdit_BqPerCountMedium_editingFinished()
{
    double val = ui->lineEdit_BqPerCountMedium->text().toDouble();
    if(val != 0.)
    {
        Settings::set(Settings::Key::BqPerCountMedium, Settings::Section::Main) =
                ui->lineEdit_BqPerCountMedium->text();
        this->BqPerCountMedium = val;
    }
}

void ChamberWindow::on_pushButton_settings_clicked()
{
    settingsWindow->show();
}
