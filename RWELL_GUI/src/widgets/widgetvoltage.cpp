#include "widgetvoltage.h"
#include "ui_widgetvoltage.h"
#include "uistyle.h"
#include <QIcon>
#include <QMessageBox>

WidgetVoltage::WidgetVoltage(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetVoltage)
{
    ui->setupUi(this);

    // internal frame voltage value
    ui->frame_borderValue->setStyleSheet(UiStyle::card());

    ui->horizontalLayout_borderValue->setParent(nullptr);
    ui->frame_borderValue->setLayout(ui->horizontalLayout_borderValue);

    // external frame
    ui->frame_borderExternal->setStyleSheet(" QFrame { background: transparent; border: none; } ");

    ui->verticalLayout_borderExternal->setParent(nullptr);
    ui->frame_borderExternal->setLayout(ui->verticalLayout_borderExternal);

    // icon
    int headIconSize = 24;
    QIcon headIcon(":/img/icon_voltage.png");
    ui->label_headIcon->clear();
    ui->label_headIcon->setPixmap(headIcon.pixmap(headIconSize,headIconSize));
    ui->label_headIcon->setStyleSheet(UiStyle::label());

    // head text
    QFont headFont = UiStyle::titleFont();

    QString headTextColor = "color: black;";
    ui->label_headText->clear();
    ui->label_headText->setStyleSheet(UiStyle::label());
    ui->label_headText->setFont(headFont);
    ui->label_headText->setText("Напряжение");


    // buttons
    buttonsFont = UiStyle::textFont();

    // change voltage button
    ui->pushButton_changeVoltage->setFont(buttonsFont);
    ui->pushButton_changeVoltage->setText("Изменить напряжение");
    ui->pushButton_changeVoltage->setFocusPolicy( Qt::FocusPolicy::NoFocus );
    ui->pushButton_changeVoltage->setStyleSheet(UiStyle::primaryButton());

    // label Voltage value measurements
    ui->label_value->setStyleSheet(UiStyle::label());
    ui->label_value->setFont(buttonsFont);
    //ui->label_value->setText("Величина (−), В:");
    ui->label_value->setText("Величина (−), В:");

    // line edit voltage input
    ui->lineEdit_voltageInput->setStyleSheet(QString()); // общий стиль полей (uistyle.h)
    ui->lineEdit_voltageInput->setFont(buttonsFont);
    ui->lineEdit_voltageInput->setText(QString::number(0));

    // строка состояния подгонки
    labelStatus = new QLabel();
    labelStatus->setWordWrap(true);
    labelStatus->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    QFont statusFont = buttonsFont;
    statusFont.setPixelSize(12);
    labelStatus->setFont(statusFont);
    // запрет напряжения ниже 30 В по модулю (кроме 0); галочку можно снять
    checkMinVoltage = new QCheckBox(QString("Не ниже %1 В (кроме 0)").arg(kMinVoltage));
    checkMinVoltage->setChecked(true);
    checkMinVoltage->setFont(statusFont);
    checkMinVoltage->setFocusPolicy(Qt::NoFocus);
    checkMinVoltage->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    checkMinVoltage->setToolTip(QString("Ненулевое напряжение меньше %1 В по модулю задать нельзя. "
                                        "Снимите галочку, чтобы задать любое.").arg(kMinVoltage));
    ui->verticalLayout_borderExternal->addWidget(checkMinVoltage);
    ui->verticalLayout_borderExternal->addWidget(labelStatus);

    // включение / выключение высокого (в заголовке блока)
    buttonHV = new QPushButton();
    buttonHV->setFocusPolicy(Qt::NoFocus);
    buttonHV->setFixedHeight(26);
    buttonHV->setMinimumWidth(110);
    buttonHV->setFont(statusFont);
    ui->horizontalLayout->addWidget(buttonHV);
    connect(buttonHV, SIGNAL(clicked()), this, SLOT(onHVToggle()));
    drawHVButton();

    // рабочий режим: одна кнопка "Подать высокое (−500 В)" / "Снять высокое"
    buttonWork = new QPushButton();
    buttonWork->setFont(buttonsFont);
    buttonWork->setFocusPolicy(Qt::NoFocus);
    buttonWork->setFixedHeight(34);
    ui->verticalLayout_borderExternal->insertWidget(1, buttonWork);
    connect(buttonWork, &QPushButton::clicked, this, &WidgetVoltage::onWorkButtonClicked);
    // сервисный режим - ручная установка любого напряжения
    checkService = new QCheckBox("Сервис: ручная установка");
    checkService->setFont(statusFont);
    checkService->setFocusPolicy(Qt::NoFocus);
    checkService->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    checkService->setToolTip("Без галочки доступны только 0 и −500 В одной кнопкой. "
                             "С галочкой - любое напряжение и включение/выключение источника.");
    ui->verticalLayout_borderExternal->addWidget(checkService);
    connect(checkService, &QCheckBox::toggled, this, &WidgetVoltage::setServiceMode);
    setServiceMode(false);
}

void WidgetVoltage::drawHVButton()
{
    const QString c = hvOn ? "rgb(40,160,80)" : "rgb(150,150,150)";
    buttonHV->setText(hvOn ? "ВН включено" : "ВН выключено");
    buttonHV->setToolTip(hvOn ? "Нажмите, чтобы выключить высокое" : "Нажмите, чтобы включить высокое");
    buttonHV->setStyleSheet("QPushButton { border: 1px solid " + c + "; border-radius: 6px;"
                            " background-color: " + c + "; color: white; padding: 0px 10px; }"
                            "QPushButton:disabled { background-color: rgb(200,200,200); border-color: rgb(200,200,200); }");
    ui->pushButton_changeVoltage->setEnabled(hvOn);
    ui->lineEdit_voltageInput->setEnabled(hvOn);
}

void WidgetVoltage::switchOffSourceAtZero()
{
    // ЗАГЛУШКА: в RWELL нет реле, отключать источник ВН нечем - отправлена только уставка 0.
    // Когда реле появится: через 150 мс (следующий цикл обмена, чтобы не затереть уставку)
    // вызвать client->enableHV(false), затем hvOn = false; drawHVButton();
    showStatus("Задано 0 В (без подгонки). Отключение источника не выполнено: в RWELL нет реле");
}

void WidgetVoltage::resetHVState(bool on)
{
    // после подключения прибор включён с уставкой 0
    hvOn = on;
    regTarget = 0;
    drawHVButton();
    updateWorkButton();
}

void WidgetVoltage::restoreVoltage(int volts)
{
    if(!client || volts <= 0)
    {
        return;
    }
    if(!hvOn)
    {
        hvOn = true;
        client->enableHV(true);
        drawHVButton();
    }
    startRegulation(qMin(volts, static_cast<int>(kMaxVoltage)));
    updateWorkButton();
    showStatus(QString("Связь восстановлена: подаётся −%1 В").arg(volts));
}

void WidgetVoltage::onHVToggle()
{
    QTimer::singleShot(0, this, [this]() { updateWorkButton(); });
    if(!client)
    {
        return;
    }
    hvOn = !hvOn;
    if(!hvOn)
    {
        abortRegulation("Подгонка прервана: высокое выключено");
        showStatus("Высокое выключено");
    }
    else
    {
        showStatus("Высокое включено, уставка " + (regTarget ? "−" + QString::number(regTarget) : QString("0")) + " В");
    }
    client->enableHV(hvOn);
    drawHVButton();
}

WidgetVoltage::~WidgetVoltage()
{
    delete ui;
}

void WidgetVoltage::setClient(RWELLClient *cli)
{
    this->client = cli;
}

int WidgetVoltage::getInputVoltage()
{
    return ui->lineEdit_voltageInput->text().toInt();
}

void WidgetVoltage::on_pushButton_changeVoltage_clicked()
{
    const int maxVoltage = kMaxVoltage;
    int targetVoltage = qAbs(ui->lineEdit_voltageInput->text().toInt()); // ВН только отрицательное: вводится модуль
    if(this->client)
    {
        if(targetVoltage > maxVoltage) // check range
        {
            // bad value
            QMessageBox::critical(this,
                                  "Ошибка!",
                                  "Допустимый диапазон:\nV мин. = 0 В\nV макс. = −" + QString::number(maxVoltage) + " B"
                                  );
        }
        else if(targetVoltage != 0 && targetVoltage < kMinVoltage && checkMinVoltage->isChecked())
        {
            QMessageBox::warning(this,
                                 "Напряжение",
                                 QString("Ненулевое напряжение меньше %1 В по модулю задать нельзя.\n"
                                         "Допустимо: 0 или от −%1 до −%2 В.\n"
                                         "Чтобы задать меньше, снимите галочку «Не ниже %1 В».").arg(kMinVoltage).arg(maxVoltage));
        }
        else
        {
            ui->lineEdit_voltageInput->setText(QString::number(targetVoltage));
            if(targetVoltage == 0)
            {
                setZeroVoltage();
            }
            else
            {
                // задаём и подгоняем по измеренному значению
                startRegulation(targetVoltage);
            }
        }
    }
}

int WidgetVoltage::measuredVoltage()
{
    // напряжение приходит как int16
    return client ? qAbs(static_cast<int>(static_cast<int16_t>(client->getHV()))) : 0;
}

void WidgetVoltage::applySetpoint(int volts)
{
    const int vmax = kMaxVoltage;
    volts = qBound(0, volts, vmax);
    regSetpoint = volts;
    this->client->setHV(static_cast<uint16_t>(volts));
}

void WidgetVoltage::showStatus(const QString &text)
{
    if(labelStatus)
    {
        labelStatus->setText(text);
    }
    emit regulationMessage(text);
}

void WidgetVoltage::setZeroVoltage()
{
    // 0 В: уставка отправляется сразу, без подгонки по измеренному
    if(regActive)
    {
        regActive = false;
        if(regTimer) regTimer->stop();
    }
    regTarget = 0;
    applySetpoint(0);
    setRegulationButton(0, QString(), QString());
    switchOffSourceAtZero();
    updateWorkButton();
}

void WidgetVoltage::onWorkButtonClicked()
{
    // рабочий режим: только 0 и −500 В
    if(!client)
    {
        return;
    }
    if(regTarget != 0)
    {
        setZeroVoltage();
        return;
    }
    if(!hvOn)
    {
        // источник был выключен кнопкой в сервисном режиме - включаем, уставку - следующим циклом обмена
        hvOn = true;
        client->enableHV(true);
        drawHVButton();
        QTimer::singleShot(150, this, [this]() { startRegulation(kWorkVoltage); updateWorkButton(); });
        regTarget = kWorkVoltage;
        updateWorkButton();
        return;
    }
    startRegulation(kWorkVoltage);
    updateWorkButton();
}

void WidgetVoltage::updateWorkButton()
{
    if(!buttonWork)
    {
        return;
    }
    const bool applied = regTarget != 0;
    buttonWork->setText(applied ? QString("Снять высокое (0 В)") : QString("Подать высокое (−%1 В)").arg(kWorkVoltage));
    buttonWork->setToolTip(applied ? "Установить 0 В" : QString("Установить −%1 В с подгонкой по измеренному").arg(kWorkVoltage));
    buttonWork->setStyleSheet(applied ? UiStyle::secondaryButton() : UiStyle::primaryButton());
}

void WidgetVoltage::setServiceMode(bool on)
{
    // сервисный режим: любое напряжение, кнопка включения источника, запрет ниже 30 В
    ui->frame_borderValue->setVisible(on);
    checkMinVoltage->setVisible(on);
    buttonHV->setVisible(on);
    buttonWork->setVisible(!on);
    updateWorkButton();
}

void WidgetVoltage::startRegulation(int target)
{
    if(!client)
    {
        return;
    }
    if(!regTimer)
    {
        regTimer = new QTimer(this);
        regTimer->setInterval(50);
        connect(regTimer, SIGNAL(timeout()), this, SLOT(regulationTick()));
    }
    regActive = true;
    regTarget = target;
    regPass = 0;
    regSet.clear();
    regMeas.clear();
    regFrames.clear();
    regLastMessage = -1;
    applySetpoint(target);
    regClock.start();
    regTimer->start();
    showStatus(QString("Задано −%1 В, подгонка 1/%2...").arg(target).arg(kMaxCorrections + 1));
    setRegulationButton(1, QString("Подгонка 1/%1").arg(kMaxCorrections + 1), QString("Идёт подгонка напряжения до −%1 В").arg(target));
}

void WidgetVoltage::setNormalButton()
{
    ui->pushButton_changeVoltage->setText("Изменить напряжение");
    ui->pushButton_changeVoltage->setToolTip(QString());
    ui->pushButton_changeVoltage->setStyleSheet(UiStyle::primaryButton());
}

void WidgetVoltage::setRegulationButton(int kind, const QString &text, const QString &tooltip)
{
    QPushButton* b = ui->pushButton_changeVoltage;
    const int gen = ++regButtonGeneration;
    if(kind == 0)
    {
        setNormalButton();
        return;
    }
    QString color = "rgb(60,120,230)";      // 1: идёт подгонка (синяя)
    QString border = "rgb(50,100,210)";
    if(kind == 2) { color = "rgb(40,160,80)";  border = "rgb(30,130,60)"; }   // готово (зелёная)
    if(kind == 3) { color = "rgb(230,140,30)"; border = "rgb(200,110,20)"; }  // предупреждение (оранжевая)
    b->setText(text);
    b->setToolTip(tooltip);
    b->setStyleSheet(
                "QPushButton { border: 1px solid " + border + "; border-radius: 6px;"
                " background-color: " + color + "; color: white; padding: 0px 12px; min-height: 26px; }"
                "QPushButton:hover { background-color: " + color + "; }"
                "QPushButton:disabled { border-color: rgb(205,205,205); background-color: rgb(215,215,215); color: white; }");
    if(kind != 1)
    {
        // итог показываем несколько секунд, затем возвращаем обычную кнопку
        QTimer::singleShot(8000, this, [this, gen]() {
            if(gen == regButtonGeneration && !regActive)
            {
                setRegulationButton(0, QString(), QString());
            }
        });
    }
}

void WidgetVoltage::stopRegulation(const QString &message, int kind, const QString &buttonText)
{
    regActive = false;
    if(regTimer)
    {
        regTimer->stop();
    }
    if(!message.isEmpty())
    {
        showStatus(message);
    }
    if(kind == 0)
    {
        setRegulationButton(0, QString(), QString());
    }
    else
    {
        setRegulationButton(kind, buttonText, message);
    }
}

void WidgetVoltage::abortRegulation(const QString &reason)
{
    if(regActive)
    {
        stopRegulation(reason, 3, "Прервано");
    }
}

void WidgetVoltage::regulationTick()
{
    if(!regActive || !client)
    {
        return;
    }
    if(!client->isConnected())
    {
        stopRegulation("Подгонка прервана: нет связи с прибором", 3, "Прервано");
        return;
    }

    // собираем измеренные значения по новым кадрам (с метками времени)
    const qint64 ms = regClock.elapsed();
    const int msg = client->getMessageNum();
    if(msg != regLastMessage)
    {
        regLastMessage = msg;
        regFrames.push_back(qMakePair(ms, measuredVoltage()));
        while(regFrames.size() > 1 && regFrames.first().first < ms - kSettleWindowMs)
        {
            regFrames.pop_front();
        }
    }

    // Установилось, если за последние kSettleWindowMs разброс не больше 1 В
    // и среднее первой половины окна совпадает со средним второй (нет медленного хода).
    bool settled = false;
    if(ms >= kSettleMinMs && regFrames.size() >= 4 &&
       (regFrames.last().first - regFrames.first().first) >= kSettleWindowMs * 9 / 10)
    {
        int lo = regFrames.first().second, hi = lo;
        const qint64 mid = regFrames.first().first + (regFrames.last().first - regFrames.first().first) / 2;
        double s1 = 0, s2 = 0;
        int n1 = 0, n2 = 0;
        for(const auto& f : regFrames)
        {
            lo = qMin(lo, f.second);
            hi = qMax(hi, f.second);
            if(f.first < mid) { s1 += f.second; n1++; } else { s2 += f.second; n2++; }
        }
        const bool drift = (n1 > 0 && n2 > 0) && (qAbs(s1 / n1 - s2 / n2) > 0.6);
        settled = ((hi - lo) <= 1) && !drift;
    }
    const bool timeout = ms >= kSettleTimeoutMs;
    if(!settled && !timeout)
    {
        if((ms % 1000) < 60)
        {
            showStatus(QString("Цель −%1 В, уставка −%2 В, измерено −%3 В, ожидание установления (%4 с)...")
                       .arg(regTarget).arg(regSetpoint).arg(measuredVoltage()).arg(ms / 1000));
        }
        return;
    }

    // установилось (или вышло время) - оцениваем результат прохода
    double sum = 0;
    for(const auto& f : regFrames)
    {
        sum += f.second;
    }
    const int meas = regFrames.isEmpty() ? measuredVoltage() : qRound(sum / regFrames.size());
    if(timeout && !settled)
    {
        showStatus(QString("За %1 с не установилось (измерено −%2 В), оценка как есть").arg(kSettleTimeoutMs / 1000).arg(meas));
    }
    regSet.push_back(regSetpoint);
    regMeas.push_back(meas);

    const int err = regTarget - meas;
    if(regTarget > 0 && regPass == 0 && meas < regTarget / 5)
    {
        // выход не отзывается - подгонять нечего
        applySetpoint(regTarget);
        stopRegulation(QString("Измерено −%1 В при заданных −%2 В: проверьте высокое").arg(meas).arg(regTarget),
                       3, "Нет отклика");
        return;
    }

    if(err == 0 || regPass >= kMaxCorrections)
    {
        // выбираем уставку, давшую наименьшее отклонение
        int best = 0;
        for(int i = 1; i < regSet.size(); i++)
        {
            if(qAbs(regTarget - regMeas[i]) < qAbs(regTarget - regMeas[best]))
            {
                best = i;
            }
        }
        if(regSet[best] != regSetpoint)
        {
            applySetpoint(regSet[best]);
        }
        const int finalErr = regTarget - regMeas[best];
        const bool ok = qAbs(finalErr) <= 1;
        stopRegulation(QString("Цель −%1 В, уставка −%2 В, измерено −%3 В (отклонение %4 В), проходов: %5")
                       .arg(regTarget).arg(regSet[best]).arg(regMeas[best]).arg(finalErr).arg(regPass + 1),
                       ok ? 2 : 3,
                       ok ? QString("Готово −%1 В").arg(regMeas[best]) : QString("Откл. %1 В").arg(finalErr));
        return;
    }

    // следующая уставка: по двум последним точкам (секущая), иначе уставка + ошибка
    double slope = 1.0;
    if(regSet.size() >= 2)
    {
        const int ds = regSet[regSet.size() - 1] - regSet[regSet.size() - 2];
        const int dm = regMeas[regMeas.size() - 1] - regMeas[regMeas.size() - 2];
        if(qAbs(ds) >= kMinSecantStepVolts && dm != 0)
        {
            slope = qBound(0.5, static_cast<double>(dm) / ds, 2.0);
        }
    }
    int step = qRound(err / slope);
    if(step == 0)
    {
        step = (err > 0) ? 1 : -1;
    }
    step = qBound(-static_cast<int>(kMaxStepVolts), step, static_cast<int>(kMaxStepVolts));
    {
        const int vmax = kMaxVoltage;
        if(qBound(0, regSetpoint + step, vmax) == regSetpoint)
        {
            stopRegulation(QString("Цель −%1 В, уставка −%2 В (предел), измерено −%3 В (отклонение %4 В)")
                           .arg(regTarget).arg(regSetpoint).arg(meas).arg(err),
                           qAbs(err) <= 1 ? 2 : 3,
                           qAbs(err) <= 1 ? QString("Готово −%1 В").arg(meas) : QString("Предел −%1 В").arg(meas));
            return;
        }
    }
    regPass++;
    regFrames.clear();
    regLastMessage = -1;
    applySetpoint(regSetpoint + step);
    regClock.restart();
    setRegulationButton(1, QString("Подгонка %1/%2").arg(regPass + 1).arg(kMaxCorrections + 1),
                        QString("Идёт подгонка напряжения до −%1 В, уставка −%2 В").arg(regTarget).arg(regSetpoint));
    showStatus(QString("Цель −%1 В, измерено −%2 В, подгонка %3/%4: уставка −%5 В...")
               .arg(regTarget).arg(meas).arg(regPass + 1).arg(kMaxCorrections + 1).arg(regSetpoint));
}
