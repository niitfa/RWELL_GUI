#include "widgetfile.h"
#include "ui_widgetfile.h"
#include "uistyle.h"
#include <QFontMetrics>
#include <QMessageBox>
#include <QDir>

WidgetFile::WidgetFile(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::WidgetFile)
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
    int headIconSize = 24;
    QIcon headIcon(":/img/icon_file.png");
    ui->label_headIcon->clear();
    ui->label_headIcon->setPixmap(headIcon.pixmap(headIconSize,headIconSize));
    ui->label_headIcon->setStyleSheet(UiStyle::label());

    // head text
    QFont headFont = UiStyle::titleFont();

    QString headTextColor = "color: black;";
    ui->label_headText->clear();
    ui->label_headText->setStyleSheet(UiStyle::label());
    ui->label_headText->setFont(headFont);
    ui->label_headText->setText("Сохранение сессии");

    // buttons
    buttonsFont = UiStyle::textFont();

    // label poriod
    ui->label_period->setStyleSheet(UiStyle::label());
    ui->label_period->setFont(buttonsFont);
    ui->label_period->setText("Период:");

    // label filename
    ui->label_filename->setStyleSheet(UiStyle::label());
    ui->label_filename->setFont(buttonsFont);
    ui->label_filename->setText("Имя файла:");

    // label csv
    ui->label_csv->setStyleSheet(UiStyle::label());
    ui->label_csv->setFont(buttonsFont);
    ui->label_csv->setText(".csv");

    // line edit period
    ui->lineEdit_periodInput->setFont(buttonsFont);
    ui->lineEdit_periodInput->setText(QString::number(this->fileUpdatePeriod));

    // line edit filename
    ui->lineEdit_filename->setText(this->defaultFilename);

    // button
    this->setStartStyle(ui->pushButton_start);

    // компактная раскладка, не зависящая от шрифта системы: кнопка «Запись» - в строке заголовка справа,
    // ширина подписей и кнопки - по тексту; блок помещается в колонку канала
    const QFontMetrics fm(buttonsFont);
    const int labelW = qMax(fm.horizontalAdvance(ui->label_period->text()), fm.horizontalAdvance(ui->label_filename->text())) + 8;
    ui->label_period->setFixedWidth(labelW);
    ui->label_filename->setFixedWidth(labelW);
    ui->lineEdit_periodInput->setFixedWidth(fm.horizontalAdvance("00000") + 16);
    ui->lineEdit_filename->setMinimumWidth(60);
    ui->horizontalLayout_3->removeWidget(ui->pushButton_start);
    ui->horizontalLayout->addWidget(ui->pushButton_start);
    ui->pushButton_start->setFixedSize(qMax(fm.horizontalAdvance(" Запись"), fm.horizontalAdvance(" Стоп")) + 16 + 30, 28);
    ui->horizontalSpacer_3->changeSize(0, 0, QSizePolicy::Expanding, QSizePolicy::Minimum);
    ui->horizontalSpacer_4->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    ui->horizontalSpacer_5->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    // распорки строки заголовка не задают минимальную ширину: кнопка прижата вправо
    ui->verticalSpacer->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    ui->horizontalSpacer->changeSize(0, 0, QSizePolicy::Expanding, QSizePolicy::Minimum);
}

WidgetFile::~WidgetFile()
{
    delete ui;
}

void WidgetFile::setSession(ScanSessionFile *session)
{
    this->session = session;
}

ScanSessionFile *WidgetFile::getSession()
{
    return this->session;
}

void WidgetFile::on_lineEdit_periodInput_editingFinished()
{
    int value = ui->lineEdit_periodInput->text().toInt();
    if (value <= 0)
    {
        this->fileUpdatePeriod = 1;
        ui->lineEdit_periodInput->setText(QString::number(this->fileUpdatePeriod));
    }
    else
    {
        this->fileUpdatePeriod = value;
    }
}

void WidgetFile::setStartStyle(QPushButton *button)
{
    QIcon icon(":/img/button_icon_start.png");
    int iconSize = 16;
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize,iconSize));
    button->setFont(buttonsFont);
    button->setText(" Запись");

    button->setStyleSheet(UiStyle::primaryButton());
    button->setFocusPolicy( Qt::FocusPolicy::NoFocus );
}

void WidgetFile::setStopStyle(QPushButton *button)
{
    QIcon icon(":/img/button_icon_stop.png");
    int iconSize = 16;
    button->setIcon(icon);
    button->setIconSize(QSize(iconSize,iconSize));
    button->setFont(buttonsFont);
    button->setText(" Стоп");

    button->setStyleSheet(UiStyle::primaryButton());
    button->setFocusPolicy( Qt::FocusPolicy::NoFocus );

}

void WidgetFile::on_pushButton_start_clicked()
{
    if(this->session)
    {
        if(this->started)
        {
            ui->lineEdit_periodInput->setEnabled(1);
            ui->lineEdit_filename->setEnabled(1);
            setStartStyle(ui->pushButton_start);
            session->stop();
            this->started = 0;
        }
        else
        {
            // set filename
            if(ui->lineEdit_filename->text().isEmpty())
            {
                session->setFilename(this->defaultFilename);
                ui->lineEdit_filename->setText(this->defaultFilename);
            }
            {
                session->setFilename(ui->lineEdit_filename->text());
            }

            // start
            if(!session->start())
            {
                QMessageBox::warning(this, "Запись", "Не удалось создать файл записи. Проверьте права на запись в папку программы.");
            }
            else
            {
                ui->pushButton_start->setToolTip("Идёт запись в файл:\n" + QDir::toNativeSeparators(session->currentFilePath()));
                this->pointIndex = 0;
                this->started = 1;

                ui->lineEdit_periodInput->setDisabled(1);
                ui->lineEdit_filename->setDisabled(1);
                setStopStyle(ui->pushButton_start);
            }
        }
    }
}

void WidgetFile::update(int id)
{
    const int idx = id / this->fileUpdatePeriod;
    // номер сообщения прибора начался заново (переподключение) - продолжаем запись с нового номера
    if(idx < this->pointIndex - 100)
    {
        this->pointIndex = idx - 1;
    }
    if(this->pointIndex < idx)
    {
        this->pointIndex = id / this->fileUpdatePeriod;
        if(this->session)
        {
            this->session->update();
        }
    }
}
