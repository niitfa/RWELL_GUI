#include "widgetactivity.h"
#include "ui_widgetactivity.h"
#include "uistyle.h"
#include <QIcon>
#include <QFont>

WidgetActivity::WidgetActivity(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetActivity)
{
    ui->setupUi(this);

    // internal frame
    ui->frame_internalBorder->setStyleSheet(UiStyle::card());

    ui->horizontalLayout_internal->setParent(nullptr); //horizontalLayout_internal
    ui->frame_internalBorder->setLayout(ui->horizontalLayout_internal);

    // external frame
    ui->frame_externalBorder->setStyleSheet(UiStyle::card());
    ui->verticalLayout_external->setParent(nullptr);
    ui->frame_externalBorder->setLayout(ui->verticalLayout_external);

    // icon
    QIcon headIcon = QIcon(":/img/icon_activity.png");
    int iconSize = 24;
    ui->label_headIcon->clear();
    ui->label_headIcon->setPixmap(headIcon.pixmap(iconSize, iconSize));
    ui->label_headIcon->setStyleSheet(UiStyle::label());

    // head text
    QFont headFont = UiStyle::titleFont();

    QString headTextColor = "color: black;";
    ui->label_head->clear();
    ui->label_head->setStyleSheet(UiStyle::label());
    ui->label_head->setFont(headFont);
    ui->label_head->setText("Активность");

    // buttons
    buttonsFont = UiStyle::textFont();

    // start/stop button
    this->drawCurrentStartButtonState();
    ui->pushButton_startMeasurement->setStyleSheet(UiStyle::primaryButton());
    ui->pushButton_startMeasurement->setFocusPolicy( Qt::FocusPolicy::NoFocus );

    // reset button
    int resetButtonIconSize = 24;
    QIcon resetButtonIcon = QIcon(":/img/button_icon_reset.png");
    ui->pushButton_resetMeasurement->setIcon(resetButtonIcon);
    ui->pushButton_resetMeasurement->setIconSize(QSize(resetButtonIconSize, resetButtonIconSize));
    ui->pushButton_resetMeasurement->setFont(buttonsFont);
    ui->pushButton_resetMeasurement->setText("Сбросить");
    ui->pushButton_resetMeasurement->setFocusPolicy( Qt::FocusPolicy::NoFocus );

    // label completed measurements
    ui->label_measuresCompleted->setStyleSheet(UiStyle::label());
    ui->label_measuresCompleted->setFont(buttonsFont);
    ui->label_measuresCompleted->setText("Выполнено:");

    // label measure text
    ui->label_measureTask->setStyleSheet(UiStyle::label());
    ui->label_measureTask->setFont(buttonsFont);
    ui->label_measureTask->setText("Кол-во измерений:");

    // label measure num
    ui->label_measuresNum->setStyleSheet(UiStyle::label());
    ui->label_measuresNum->setFont(buttonsFont);
    ui->label_measuresNum->setText(QString::number(0));

    // line edit measure task
    ui->lineEdit_measuresTask->setStyleSheet(QString());
    ui->lineEdit_measuresTask->setFont(buttonsFont);
    ui->lineEdit_measuresTask->setText(QString::number(100));
}

WidgetActivity::~WidgetActivity()
{
    delete ui;
}

void WidgetActivity::setMeasuresCompleted(int val)
{
    ui->label_measuresNum->setText(QString::number(val));
}

void WidgetActivity::setClient(RWELLClient* cli)
{
    this->client = cli;
}

void WidgetActivity::drawStartStateButton()
{
    int startButtonIconSize = 16;
    QIcon startButtonIcon = QIcon(":/img/button_icon_start.png");
    ui->pushButton_startMeasurement->setIcon(startButtonIcon);
    ui->pushButton_startMeasurement->setIconSize(QSize(startButtonIconSize,startButtonIconSize));
    ui->pushButton_startMeasurement->setFont(buttonsFont);
    ui->pushButton_startMeasurement->setText("Начать измерение");

}

void WidgetActivity::drawStopStateButton()
{
    int stopButtonIconSize = 24;
    QIcon stopButtonIcon = QIcon(":/img/button_icon_pause.png");
    ui->pushButton_startMeasurement->setIcon(stopButtonIcon);
    ui->pushButton_startMeasurement->setIconSize(QSize(stopButtonIconSize,stopButtonIconSize));
    ui->pushButton_startMeasurement->setFont(buttonsFont);
    ui->pushButton_startMeasurement->setText("Остановить измерение");
}

void WidgetActivity::drawCurrentStartButtonState()
{
    if(this->buttonInStartState)
    {
        this->drawStartStateButton();
    }
    else
    {
        this->drawStopStateButton();
    }
}


void WidgetActivity::on_pushButton_startMeasurement_clicked()
{
    // start meas
    if(this->client)
    {
        int cycles = ui->lineEdit_measuresTask->text().toInt();
        //transmitter->startMeasurement(cycles);
    }
}

void WidgetActivity::on_pushButton_resetMeasurement_clicked()
{
    if(this->client)
    {
    }
}
