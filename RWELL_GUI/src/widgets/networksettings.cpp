#include "networksettings.h"
#include "ui_networksettings.h"
#include "uistyle.h"
#include <QFont>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSize>
#include <QHostAddress>
#include <iostream>
#include "settings.h"

NetworkSettings::NetworkSettings(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::NetworkSettings)
{
    ui->setupUi(this);
    this->underlineTitle();
    ui->label_title->setText("Связь с прибором");
    // те же колонки, что в разделе коэффициентов: подпись | поле
    QGridLayout* g = new QGridLayout();
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(6);
    g->setColumnMinimumWidth(0, UiStyle::kSettingsLabelWidth);
    QLabel* names[2] = { ui->label_IP, ui->label_port };
    QLineEdit* edits[2] = { ui->lineEdit_IP, ui->lineEdit_port };
    QHBoxLayout* rows[2] = { ui->horizontalLayout, ui->horizontalLayout_2 };
    const char* texts[2] = { "IP-адрес", "Порт" };
    for(int i = 0; i < 2; i++)
    {
        rows[i]->removeWidget(names[i]);
        rows[i]->removeWidget(edits[i]);
        names[i]->setText(texts[i]);
        names[i]->setFont(UiStyle::textFont());
        names[i]->setStyleSheet(UiStyle::label());
        edits[i]->setFont(UiStyle::textFont());
        edits[i]->setFixedWidth(UiStyle::kSettingsFieldWidth);
        g->addWidget(names[i], i, 0);
        g->addWidget(edits[i], i, 1);
    }
    g->setColumnStretch(2, 1);
    // старые строки (с распорками) больше не нужны - убираем, чтобы не оставляли пустое место
    for(int i = 0; i < 2; i++)
    {
        ui->verticalLayout->removeItem(rows[i]);
    }
    for(int i = 0; i < ui->verticalLayout->count(); i++)
    {
        ui->verticalLayout->setStretch(i, 0);
    }
    ui->verticalLayout->insertLayout(1, g);
    this->showAll();
}

NetworkSettings::~NetworkSettings()
{
    delete ui;
}

void NetworkSettings::applySettings()
{
    // change ip input field
    Settings::set(Settings::Key::IP, Settings::Section::Main) =
            ui->lineEdit_IP->text();
    Settings::set(Settings::Key::Port, Settings::Section::Main) =
            ui->lineEdit_port->text();
}

void NetworkSettings::show()
{
    QWidget::show();
    this->showAll();
}

void NetworkSettings::underlineTitle()
{
    // заголовок раздела - как заголовки блоков главного окна (uistyle.h), полужирный
    ui->label_title->setFont(UiStyle::font(16, true));
    ui->label_title->setStyleSheet(UiStyle::label());
}

void NetworkSettings::showAll()
{
    ui->lineEdit_IP->setText(
                Settings::get(Settings::Key::IP, Settings::Section::Main).toString()
                );
    ui->lineEdit_port->setText(
                Settings::get(Settings::Key::Port, Settings::Section::Main).toString()
                );
}

QString NetworkSettings::validatePort(const QString& strPort)
{
    const int uint16_max = 65535;
    try {
        int resInt = strPort.toInt();
        if(resInt < 0 || resInt > uint16_max)
        {
            return QString::number(
                        Settings::get(Settings::Key::Port, Settings::Section::Main).toInt()
                        );
        }
        else
        {
            return QString::number(resInt);
        }
    } catch (...)
    {
        return QString::number(
                    Settings::get(Settings::Key::Port, Settings::Section::Main).toInt()
                    );
    }
}

void NetworkSettings::on_lineEdit_IP_editingFinished()
{
    QHostAddress ipv4addr ( ui->lineEdit_IP->text() );
    // invalid address check
    if(QAbstractSocket::IPv4Protocol != ipv4addr.protocol())
    {
        ui->lineEdit_IP->setText(
                     Settings::get(Settings::Key::IP, Settings::Section::Main).toString()
                    );
    }
}

void NetworkSettings::on_lineEdit_port_editingFinished()
{
    QString validated = this->validatePort(
                ui->lineEdit_port->text()
                );
    ui->lineEdit_port->setText(validated);
}
