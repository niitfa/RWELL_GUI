#include "widgetvalue.h"
#include "ui_widgetvalue.h"
#include "uistyle.h"

WidgetValue::WidgetValue(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetValue)
{
    ui->setupUi(this);

    setValueText("0");
    setHeadText("Description, unit");

    // единый вид (uistyle.h): заголовок серый, значение тёмное
    QFont headFont = UiStyle::textFont();
    QFont valueFont = UiStyle::font(40, true);

    // border
    ui->frame_border->setStyleSheet(UiStyle::card());

    ui->verticalLayout_border->setParent(nullptr);
    ui->frame_border->setLayout(ui->verticalLayout_border);

    // head text
    ui->label_head->setFont(headFont);
    ui->label_head->setStyleSheet(UiStyle::label(UiStyle::textMuted()));

    // value text
    ui->label_value->setFont(valueFont);
    ui->label_value->setStyleSheet(UiStyle::label());
}

WidgetValue::~WidgetValue()
{
    delete ui;
}

void WidgetValue::setHeadText(QString qstr)
{
    ui->label_head->setText(qstr);
}

void WidgetValue::setValueText(QString qstr)
{
    ui->label_value->setText(qstr);
}
