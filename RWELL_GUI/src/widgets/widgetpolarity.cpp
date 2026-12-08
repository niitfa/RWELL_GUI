#include "widgetpolarity.h"
#include "ui_widgetpolarity.h"
#include "uistyle.h"

WidgetPolarity::WidgetPolarity(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetPolarity)
{
    ui->setupUi(this);

    // internal frame voltage value
    ui->frame_borderInternal->setStyleSheet(UiStyle::card());

    ui->horizontalLayout_borderInternal->setParent(nullptr);
    ui->frame_borderInternal->setLayout(ui->horizontalLayout_borderInternal);

    // external frame
    ui->frame_borderExternal->setStyleSheet(" QFrame { background: transparent; border: none; } ");

    ui->verticalLayout_borderExternal->setParent(nullptr);
    ui->frame_borderExternal->setLayout(ui->verticalLayout_borderExternal);

    // icon
    int headIconSize = 20;
    QIcon headIcon(":/img/icon_polarity.png");
    ui->label_headIcon->clear();
    ui->label_headIcon->setPixmap(headIcon.pixmap(headIconSize,headIconSize));
    ui->label_headIcon->setStyleSheet(UiStyle::label());

    // head text
    QFont headFont = UiStyle::titleFont();

    QString headTextColor = "color: black;";
    ui->label_headText->clear();
    ui->label_headText->setStyleSheet(UiStyle::label());
    ui->label_headText->setFont(headFont);
    ui->label_headText->setText("Полярность");


    // buttons
    buttonsFont.setFamily("Inter");
    buttonsFont.setPixelSize(30);
    buttonsFont.setWeight(50);

    // change plus-minus buttons
    //enableWidget(!this->lastEnabled);
    setPolarity(!this->lastPolarity);
}

WidgetPolarity::~WidgetPolarity()
{
    delete ui;
}

void WidgetPolarity::setClient(RWELLClient *cli)
{
    this->client = cli;
}

void WidgetPolarity::setEnabledStyle(QPushButton * button)
{
    if(button)
    {
        button->setStyleSheet(UiStyle::secondaryButton());
    }
}

void WidgetPolarity::setDisabledStyle(QPushButton * button)
{
    if(button)
    {
        button->setStyleSheet(UiStyle::selectedDisabledButton());
    }
}

void WidgetPolarity::setInactiveStyle(QPushButton* button)
{
    if(button)
    {
        button->setStyleSheet(
                // unpressed
                "QPushButton { border-style: outset; }"
                "QPushButton { border-radius:5px; }"
                "QPushButton { border-width:0px; }"
                "QPushButton { background-color: rgb(129,142,172); }"
                );
    }
}

void WidgetPolarity::setPlusButtonEnabled()
{
    QPushButton* button = ui->pushButton_plus;
    button->setEnabled(1);
    QIcon icon (":/img/icon_plus_dark.png");
    int iconSize = 22;
    button->setText("");
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize, iconSize));
    this->setEnabledStyle(button);
}

void WidgetPolarity::setPlusButtonDisabled()
{
    QPushButton* button = ui->pushButton_plus;
    button->setDisabled(1);
    QIcon icon (":/img/icon_plus_bright.png");
    int iconSize = 22;
    button->setText("");
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize, iconSize));
    this->setDisabledStyle(button);
}

void WidgetPolarity::setMinusButtonEnabled()
{
    QPushButton* button = ui->pushButton_minus;
    button->setEnabled(1);
    QIcon icon (":/img/icon_minus_dark.png");
    int iconSize = 25;
    button->setText("");
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize, iconSize));
    this->setEnabledStyle(button);
}

void WidgetPolarity::setMinusButtonDisabled()
{
    QPushButton* button = ui->pushButton_minus;
    button->setDisabled(1);
    QIcon icon (":/img/icon_minus_bright.png");
    int iconSize = 25;
    button->setText("");
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize, iconSize));
    this->setDisabledStyle(button);
}

void WidgetPolarity::on_pushButton_plus_clicked()
{
    if(client)
    {
        //transmitter->setPositiveVoltage();
        //setPolarity(0); // debug!!!!
    }
}

void WidgetPolarity::on_pushButton_minus_clicked()
{
    if(client)
    {
        //transmitter->setNegativeVoltage();
        //setPolarity(1); // debug!!!!
    }
}

void WidgetPolarity::setPolarity(uint8_t polarity)
{
    if((polarity != this->lastPolarity))
    {
        if(polarity) // negative
        {
            this->setMinusButtonDisabled();
            this->setPlusButtonEnabled();
        }
        else // positive
        {
            this->setPlusButtonDisabled();
            this->setMinusButtonEnabled();

        }
        this->lastPolarity = polarity;
    }
}

void WidgetPolarity::enableWidget(bool enabled)
{
    if(enabled != this->lastEnabled)
    {
        if(enabled)
        {
            this->lastPolarity = !this->lastPolarity;
            this->setPolarity(!this->lastPolarity);
        }
        else
        {
            ui->pushButton_plus->setDisabled(1);
            ui->pushButton_minus->setDisabled(1);
            if(this->lastPolarity)
            {

                this->setInactiveStyle(ui->pushButton_minus);
            }
            else
            {
                // shadow positive
                this->setInactiveStyle(ui->pushButton_plus);
            }
        }
        this->lastEnabled = enabled;
    }
}

