#include "widgetsensivity.h"
#include "ui_widgetsensivity.h"
#include "uistyle.h"
#include <QSpacerItem>
#include <QLabel>

WidgetSensivity::WidgetSensivity(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetSensivity)
{
    ui->setupUi(this);

    // internal frame voltage value
    ui->frame_borderInternal->setStyleSheet(UiStyle::card());

    ui->horizontalLayout_borderInternal->setParent(nullptr);
    ui->frame_borderInternal->setLayout(ui->horizontalLayout_borderInternal);
    // кнопки диапазона - с теми же отступами от края карточки, что и кнопки в других блоках (10 пикс.):
    // распорки по 5 пикс. по бокам давали лишние 5 + 6 пикс.
    for(int i = 0; i < ui->horizontalLayout_borderInternal->count(); i++)
    {
        if(QSpacerItem* sp = ui->horizontalLayout_borderInternal->itemAt(i)->spacerItem())
        {
            sp->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
        }
    }
    ui->horizontalLayout_borderInternal->setContentsMargins(10, 9, 10, 9);
    ui->horizontalLayout_borderInternal->setSpacing(6);

    // external frame
    ui->frame_borderExternal->setStyleSheet(" QFrame { background: transparent; border: none; } ");

    ui->verticalLayout_borderExternal->setParent(nullptr);
    ui->frame_borderExternal->setLayout(ui->verticalLayout_borderExternal);

    // icon
    int headIconSize = 20;
    QIcon headIcon(":/img/icon_sensivity.png");
    ui->label_headIcon->clear();
    ui->label_headIcon->setPixmap(headIcon.pixmap(headIconSize,headIconSize));
    ui->label_headIcon->setStyleSheet(UiStyle::label());

    // head text
    QFont headFont = UiStyle::titleFont();

    QString headTextColor = "color: black;";
    ui->label_headText->clear();
    ui->label_headText->setStyleSheet(UiStyle::label());
    ui->label_headText->setFont(headFont);
    ui->label_headText->setText("Диапазон");

    // buttons
    buttonsFont = UiStyle::textFont();

    ui->pushButton_sensivityLow->setFont(buttonsFont);
    ui->pushButton_sensivityLow->setText("Широкий");
    ui->pushButton_sensivityMedium->setFont(buttonsFont);
    ui->pushButton_sensivityMedium->setText("Средний");
    ui->pushButton_sensivityHigh->setFont(buttonsFont);
    ui->pushButton_sensivityHigh->setText("Узкий");

    setSensivity(!this->lastSensivity);
}

void WidgetSensivity::setLimitsText(const QString &text)
{
    if(!labelLimits)
    {
        labelLimits = new QLabel(this);
        labelLimits->setFont(UiStyle::captionFont());
        labelLimits->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
        labelLimits->setWordWrap(true);
        labelLimits->setToolTip("Пределы тока по цене отсчёта k и пределам насыщения АЦП (настройки)");
        // сразу под карточкой с кнопками
        const int idx = ui->verticalLayout_borderExternal->indexOf(ui->frame_borderInternal);
        ui->verticalLayout_borderExternal->insertWidget(idx >= 0 ? idx + 1 : -1, labelLimits);
    }
    labelLimits->setText(text);
}

WidgetSensivity::~WidgetSensivity()
{
    delete ui;
}

void WidgetSensivity::setClient(RWELLClient* cli)
{
    this->client = cli;
}

void WidgetSensivity::setSensivity(uint8_t sensivity)
{
    if((sensivity != this->lastSensivity))
    {
        if(sensivity == static_cast<uint8_t>(RWELLSensitivity::High))
        {
            this->setHighButtonDisabled();
            this->setMediumButtonEnabled();
            this->setLowButtonEnabled();
        }
        else if(sensivity == static_cast<uint8_t>(RWELLSensitivity::Medium))
        {
            this->setHighButtonEnabled();
            this->setMediumButtonDisabled();
            this->setLowButtonEnabled();
        }
        else if(sensivity == static_cast<uint8_t>(RWELLSensitivity::Low))
        {
            this->setHighButtonEnabled();
            this->setMediumButtonEnabled();
            this->setLowButtonDisabled();
        }
        this->lastSensivity = sensivity;
    }
}

void WidgetSensivity::setEnabledStyle(QPushButton *button)
{
    if(button)
    {
        button->setStyleSheet(UiStyle::secondaryButton());
    }
}

void WidgetSensivity::setDisabledStyle(QPushButton *button)
{
    if(button)
    {
        button->setStyleSheet(UiStyle::selectedDisabledButton());
    }
}

void WidgetSensivity::setLowButtonEnabled()
{
    QPushButton* button = ui->pushButton_sensivityLow;
    button->setEnabled(1);
    button->setText("Широкий");
    this->setEnabledStyle(button);
}

void WidgetSensivity::setLowButtonDisabled()
{
    QPushButton* button = ui->pushButton_sensivityLow;
    button->setDisabled(1);
    button->setText("Широкий");
    this->setDisabledStyle(button);
}

void WidgetSensivity::setMediumButtonEnabled()
{
    QPushButton* button = ui->pushButton_sensivityMedium;
    button->setEnabled(1);
    button->setText("Средний");
    this->setEnabledStyle(button);
}

void WidgetSensivity::setMediumButtonDisabled()
{
    QPushButton* button = ui->pushButton_sensivityMedium;
    button->setDisabled(1);
    button->setText("Средний");
    this->setDisabledStyle(button);
}

void WidgetSensivity::setHighButtonEnabled()
{
    QPushButton* button = ui->pushButton_sensivityHigh;
    button->setEnabled(1);
    button->setText("Узкий");
    this->setEnabledStyle(button);
}

void WidgetSensivity::setHighButtonDisabled()
{
    QPushButton* button = ui->pushButton_sensivityHigh;
    button->setDisabled(1);
    button->setText("Узкий");
    this->setDisabledStyle(button);
}

void WidgetSensivity::on_pushButton_sensivityLow_clicked()
{
    if(client)
    {
        client->setSensitivity(static_cast<uint8_t>(RWELLSensitivity::Low));
    }
}

void WidgetSensivity::on_pushButton_sensivityHigh_clicked()
{
    if(client)
    {
        client->setSensitivity(static_cast<uint8_t>(RWELLSensitivity::High));
    }
}

void WidgetSensivity::on_pushButton_sensivityMedium_clicked()
{
    if(client)
    {
        client->setSensitivity(static_cast<uint8_t>(RWELLSensitivity::Medium));
    }
}
