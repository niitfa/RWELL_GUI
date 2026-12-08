#include "widgetconnect.h"
#include "uistyle.h"
#include "ui_widgetconnect.h"
#include "mainwindow.h"
#include <QThread>
#include <settings.h>
#include <QSettings>
#include <QDateTime>

WidgetConnect::WidgetConnect(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetConnect)
{
    ui->setupUi(this);
    // кнопка и индикатор одной высоты, по центру строки - значок и кружок на одной линии
    ui->pushButton_connect->setFixedSize(UiStyle::kControlHeight, UiStyle::kControlHeight);
    ui->radioButton_status->setFixedHeight(UiStyle::kControlHeight);
    ui->horizontalLayout->setAlignment(ui->pushButton_connect, Qt::AlignVCenter);
    ui->horizontalLayout->setAlignment(ui->radioButton_status, Qt::AlignVCenter);
    setupStatusLED();
    drawCurrentButtonStyle();
}

WidgetConnect::~WidgetConnect()
{
    delete timer;
    delete ui;
}

void WidgetConnect::setTCPClient(TCPClient *client)
{
    this->client = client;
}

void WidgetConnect::setConnectionEstablishedCallback(std::function<void ()>& f)
{
    this->connectionEstablishedCallback = f;
}

void WidgetConnect::setConnectionLostCallback(std::function<void ()>& f)
{
    this->connectionLostCallback = f;
}

void WidgetConnect::setupStatusLED()
{
    this->statusLED = new StatusLED(ui->radioButton_status, nullptr);
    this->statusLED->drawNoData();
}

void WidgetConnect::drawCurrentButtonStyle()
{
    QPushButton* button = ui->pushButton_connect;
    if(this->buttonConnectState)
    {
        button->setText("");
        button->setStyleSheet(UiStyle::iconButton(false));
        drawButtonIcon();
    }
    else
    {
        button->setText("");
        button->setStyleSheet(UiStyle::iconButton(true));
        drawButtonIcon();
    }
}

void WidgetConnect::drawButtonIcon()
{
    QPushButton* button = ui->pushButton_connect;
    button->setIcon(QIcon(":/img/button_icon_connect.png"));
    button->setIconSize(QSize(18, 18)); // по центру кнопки 28x28
}

void WidgetConnect::watchdogEnable()
{
    if(!this->timer)
    {
        this->timer = new QTimer();
        this->timer->setSingleShot(false);
        this->timer->setInterval(this->wdInterval_ms);
        QObject::connect(this->timer, SIGNAL(timeout()), this, SLOT(watchdogTick()));
    }
    this->wdState = WatchdogState::Init;
    this->timer->start();
}

void WidgetConnect::watchdogDisable()
{
    if(this->timer)
    {
        this->timer->stop();
    }
}

void WidgetConnect::watchdogTick()
{
    switch ( this->wdState )
    {
    case WatchdogState::Init:
        this->wdConnectionCounter = (this->wdConnectionTime_ms / this->wdInterval_ms) + 1;
        this->statusLED->drawProcess();
        this->client->start();
        this->wdState = WatchdogState::WaitingForConnection;
        break;
    case WatchdogState::WaitingForConnection:
        if(this->wdConnectionCounter--)
        {
            if(this->client && this->client->isConnected())
            {
                this->statusLED->drawReady();
                this->buttonConnectState = false;
                this->drawCurrentButtonStyle();
                this->lastReconnect = this->reconnecting;
                this->reconnecting = false;
                this->wasEstablished = true;
                updateTooltips();
                this->connectionEstablishedCallback();
                this->wdState = WatchdogState::ConnectionEstablished;
            }
        }
        else
        {
            this->wdState = WatchdogState::ConnectionLost;
        }
        break;
    case WatchdogState::ConnectionEstablished:
        if(this->client && !this->client->isConnected())
        {
            this->wdState = WatchdogState::ConnectionLost;
        }
        break;
    case WatchdogState::ConnectionLost:
    {
        this->statusLED->drawError();
        const bool auto_ = this->wasEstablished && QSettings().value("Connection/autoReconnect", true).toBool();
        if(auto_)
        {
            // обрыв связи (например, пропало питание прибора): окно блокируется один раз. Клиент не останавливается -
            // он сам переоткрывает сокет и пытается подключиться (таймаут 0,5 с), окно при этом не замирает.
            // Кнопка остаётся нажатой - ею можно прекратить попытки
            if(!this->reconnecting)
            {
                this->reconnecting = true;
                this->lostAt = QDateTime::currentMSecsSinceEpoch();
                this->buttonConnectState = false;
                this->drawCurrentButtonStyle();
                updateTooltips();
                this->connectionLostCallback();
            }
            this->wdReconnectCounter = 0;
            this->wdState = WatchdogState::ReconnectWait;
            break;
        }
        this->client->stop();
        this->reconnecting = false;
        this->wasEstablished = false;
        this->buttonConnectState = true;
        this->drawCurrentButtonStyle();
        updateTooltips();
        this->watchdogDisable();
        this->connectionLostCallback();
        break;
    }
    case WatchdogState::ReconnectWait:
        // индикатор мигает: идут попытки подключения
        if((++this->wdReconnectCounter) % 2)
        {
            this->statusLED->drawProcess();
        }
        else
        {
            this->statusLED->drawError();
        }
        if(this->client && this->client->isConnected())
        {
            // связь вернулась - устойчиво (проверка на следующем тике, как при обычном подключении)
            this->wdConnectionCounter = (this->wdConnectionTime_ms / this->wdInterval_ms) + 1;
            this->wdState = WatchdogState::WaitingForConnection;
        }
        break;
    case WatchdogState::DisconnectedByUser:
    {
        const bool wasReconnecting = this->reconnecting;
        this->reconnecting = false;
        this->wasEstablished = false;
        this->statusLED->drawNoData();
        this->buttonConnectState = true;
        this->drawCurrentButtonStyle();
        updateTooltips();
        this->client->stop();
        this->watchdogDisable();
        if(!wasReconnecting)
        {
            this->connectionLostCallback(); // при переподключении окно уже заблокировано
        }
        break;
    }
    }
}

void WidgetConnect::on_pushButton_connect_clicked()
{
    if(this->buttonConnectState)
    {
        if(this->client)
        {
           this->client->setIP(Settings::get(Settings::Key::IP, Settings::Section::Main).toString().toStdString());
           this->client->setPort(static_cast<uint16_t>(Settings::get(Settings::Key::Port, Settings::Section::Main).toInt()));
           watchdogEnable();
        }
    }
    else
    {
        if(this->client)
        {
            this->wdState = WatchdogState::DisconnectedByUser;
        }
    }
}

void WidgetConnect::updateTooltips()
{
    QString tip;
    if(reconnecting)
    {
        tip = "Связь потеряна в " + QDateTime::fromMSecsSinceEpoch(lostAt).toString("HH:mm:ss") +
              ", идёт переподключение. Нажмите, чтобы прекратить.";
    }
    else if(!buttonConnectState)
    {
        tip = "Связь с прибором установлена. Нажмите, чтобы отключиться.";
    }
    else
    {
        tip = "Подключиться к прибору";
    }
    ui->pushButton_connect->setToolTip(tip);
    ui->radioButton_status->setToolTip(tip);
}
