#include "widgetactivitytab.h"
#include "uistyle.h"
#include <QGridLayout>
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QFont>
#include <QFontMetrics>
#include <QtMath>
#include <cmath>
#include <QSpinBox>
#include <QSettings>
#include <QShowEvent>
#include <QDateTimeEdit>
#include <QToolButton>
#include <QTimer>
#include "widgethalflifetab.h"

namespace {
QString blueButtonStyle(bool running)
{
    const QString c = running ? "rgb(230,140,30)" : "rgb(60,120,230)";
    const QString b = running ? "rgb(200,110,20)" : "rgb(50,100,210)";
    return "QPushButton { border: 1px solid " + b + "; border-radius: 6px;"
           " background-color: " + c + "; color: white; padding: 0px 12px; min-height: 26px; }"
           "QPushButton:disabled { background-color: rgb(200,200,200); border-color: rgb(180,180,180); }";
}

double parseNumber(const QString& text, bool* ok)
{
    QString t = text.trimmed();
    t.replace(',', '.');
    return t.toDouble(ok);
}

const int kSwitchTimeoutMs = 10000; // прибор должен переключиться за это время
const int kWrongRangeMs = 1500;     // кратковременный "чужой" код чувствительности не прерывает замер
}

void WidgetActivityTab::formatActivityParts(double mbq, int digits, QString &number, QString &unit)
{
    const double a = qAbs(mbq);
    if(a >= 1000.0)
    {
        number = QString::number(mbq / 1000.0, 'g', digits);
        unit = "ГБк";
    }
    else if(a >= 1.0 || a == 0.0)
    {
        number = QString::number(mbq, 'g', digits);
        unit = "МБк";
    }
    else
    {
        number = QString::number(mbq * 1000.0, 'g', digits);
        unit = "кБк";
    }
}

QString WidgetActivityTab::formatActivity(double mbq, int digits)
{
    const double a = qAbs(mbq);
    if(a >= 1000.0)
    {
        return QString::number(mbq / 1000.0, 'g', digits) + " ГБк";
    }
    if(a >= 1.0 || a == 0.0)
    {
        return QString::number(mbq, 'g', digits) + " МБк";
    }
    return QString::number(mbq * 1000.0, 'g', digits) + " кБк";
}

WidgetActivityTab::WidgetActivityTab(RWELLCalibration *calibration, QWidget *parent)
    : QWidget(parent), calib(calibration)
{
    QFont font;
    font.setFamily("Inter");
    font.setPixelSize(15);
    setFont(font);

    QGridLayout* g = new QGridLayout(this);
    g->setContentsMargins(8, 6, 8, 6);
    g->setHorizontalSpacing(10);
    g->setVerticalSpacing(6);

    // строка 0: нуклид
    g->addWidget(new QLabel("Нуклид:"), 0, 0);
    comboNuclide = new QComboBox();
    comboNuclide->setMinimumWidth(170);
    buttonAddNuclide = new QPushButton("+");
    buttonAddNuclide->setToolTip("Добавить нуклид");
    buttonAddNuclide->setFixedWidth(32);
    editS = new QLineEdit();
    editS->setMaximumWidth(110);
    editS->setToolTip("Чувствительность камеры к нуклиду: ток на единицу активности, пА/МБк");
    QHBoxLayout* hNuc = new QHBoxLayout();
    hNuc->setSpacing(6);
    hNuc->addWidget(comboNuclide);
    hNuc->addWidget(buttonAddNuclide);
    hNuc->addSpacing(16);
    hNuc->addWidget(new QLabel("Коэффициент, пА/МБк:"));
    hNuc->addWidget(editS);
    editRefA = new QLineEdit();
    editRefA->setMaximumWidth(120);
    editRefA->setMinimumWidth(QFontMetrics(font).horizontalAdvance("активность") + 18);
    editRefA->setPlaceholderText("активность");
    editRefA->setToolTip("Активность образцового источника, МБк, на дату справа. Поместите его в камеру и нажмите «Рассчитать»: "
                         "ток за вычетом фона усредняется за заданное время, "
                         "коэффициент = средний ток / активность за время накопления (с учётом распада).");
    buttonFitS = new QPushButton("Рассчитать");
    buttonFitS->setFocusPolicy(Qt::NoFocus);
    progressFit = new QProgressBar();
    progressFit->setMaximumWidth(100);
    progressFit->setTextVisible(false);
    progressFit->setRange(0, 1000);
    progressFit->hide();
    // время накопления при расчёте коэффициента - рядом с кнопкой (общее с подгонкой k на вкладке «Ток»)
    spinFit = new QSpinBox();
    spinFit->setRange(3, 600);
    spinFit->setSuffix(" с");
    spinFit->setValue(QSettings().value("Fit/seconds", 10).toInt());
    spinFit->setToolTip("Время накопления тока при расчёте коэффициента. Для слабого источника берите больше: "
                        "СКО среднего показывается перед применением.");
    connect(spinFit, QOverload<int>::of(&QSpinBox::valueChanged), this, [](int v) { QSettings().setValue("Fit/seconds", v); });
    hNuc->addStretch(1);
    g->addLayout(hNuc, 0, 1);

    // строка 1: эталон - активность на дату; к моменту замера пересчитывается по T½ нуклида
    dateRef = new QDateTimeEdit(QDateTime::currentDateTime());
    dateRef->setDisplayFormat("dd.MM.yyyy HH:mm");
    dateRef->setCalendarPopup(true);
    dateRef->setToolTip("Дата и время, на которые указана активность эталона (по паспорту или по измерению). "
                        "Активность пересчитывается на время накопления по периоду полураспада нуклида.");
    QToolButton* buttonNow = new QToolButton();
    buttonNow->setText("сейчас");
    buttonNow->setFocusPolicy(Qt::NoFocus);
    buttonNow->setToolTip("Активность указана на текущий момент");
    connect(buttonNow, &QToolButton::clicked, this, [this]() { dateRef->setDateTime(QDateTime::currentDateTime()); });
    labelRefInfo = new QLabel();
    labelRefInfo->setStyleSheet("color: rgb(110,110,110);");
    QHBoxLayout* hRef = new QHBoxLayout();
    hRef->setSpacing(6);
    hRef->addWidget(editRefA);
    hRef->addWidget(new QLabel("МБк на"));
    hRef->addWidget(dateRef);
    hRef->addWidget(buttonNow);
    hRef->addSpacing(12);
    hRef->addWidget(spinFit);
    hRef->addWidget(buttonFitS);
    hRef->addWidget(progressFit);
    hRef->addSpacing(12);
    hRef->addWidget(labelRefInfo, 1);
    connect(buttonFitS, SIGNAL(clicked()), this, SLOT(onFitSClicked()));
    g->addWidget(new QLabel("Эталон:"), 1, 0);
    g->addLayout(hRef, 1, 1);

    // строка 2: фон
    g->addWidget(new QLabel("Фон:"), 2, 0);
    buttonBackground = new QPushButton();
    buttonBackground->setToolTip("Без источника в камере. Фон измеряется на всех трёх диапазонах, "
                                 "диапазон переключается автоматически.");
    buttonBackgroundReset = new QPushButton("Сбросить");
    buttonBackgroundReset->setFocusPolicy(Qt::NoFocus);
    labelBackground = new QLabel();
    QHBoxLayout* hBg = new QHBoxLayout();
    hBg->setSpacing(6);
    hBg->addWidget(buttonBackground);
    hBg->addWidget(buttonBackgroundReset);
    progressBg = new QProgressBar();
    progressBg->setMaximumWidth(140);
    progressBg->setTextVisible(false);
    progressBg->setRange(0, 1000);
    progressBg->hide();
    hBg->addWidget(progressBg);
    hBg->addSpacing(12);
    hBg->addWidget(labelBackground);
    labelBgMsg = new QLabel();
    labelBgMsg->setStyleSheet("color: rgb(110,110,110);");
    hBg->addSpacing(12);
    hBg->addWidget(labelBgMsg, 1);
    g->addLayout(hBg, 2, 1);

    // текущая активность - крупно в отдельной карточке в левой колонке окна (activityPanel()),
    // под графиком остаются только действия: нуклид, фон, замер
    panel = new QFrame();
    panel->setObjectName("activityPanel");
    panel->setStyleSheet(UiStyle::card("QFrame#activityPanel"));
    QVBoxLayout* pv = new QVBoxLayout(panel);
    pv->setContentsMargins(12, 8, 12, 10);
    pv->setSpacing(2);
    QHBoxLayout* ph = new QHBoxLayout();
    QLabel* pTitle = new QLabel("Активность");
    pTitle->setFont(UiStyle::titleFont());
    pTitle->setStyleSheet(UiStyle::label());
    labelPanelNuclide = new QLabel();
    labelPanelNuclide->setFont(UiStyle::textFont());
    labelPanelNuclide->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    labelPanelNuclide->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    ph->addWidget(pTitle);
    ph->addStretch(1);
    ph->addWidget(labelPanelNuclide);
    pv->addLayout(ph);
    labelActivity = new QLabel(); // пока нет данных - пусто (прочерк крупным шрифтом выглядел как минус)
    QFont big = UiStyle::font(44, true);
    labelActivity->setFont(big);
    labelActivity->setStyleSheet(UiStyle::label());
    // число выравнивается вправо в поле постоянной ширины, единицы - отдельно справа: не скачут
    // число - вправо в поле постоянной ширины, единицы - в своём поле постоянной ширины справа:
    // при смене числа единицы не сдвигаются. Обе надписи одной высоты и прижаты к низу,
    // единицы приподняты на разницу "хвостов" шрифтов - стоят на одной базовой линии с числом
    const QFont unitFont = UiStyle::font(28, true);
    const QFontMetrics fmBig(big), fmUnit(unitFont);
    labelActivity->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    labelActivity->setFixedWidth(fmBig.horizontalAdvance("−000.000") + 8);
    labelActivity->setFixedHeight(fmBig.height());
    labelActivityUnit = new QLabel();
    labelActivityUnit->setFont(unitFont);
    labelActivityUnit->setStyleSheet(UiStyle::label());
    labelActivityUnit->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
    labelActivityUnit->setFixedWidth(fmUnit.horizontalAdvance("ГБк") + 12);
    labelActivityUnit->setFixedHeight(fmBig.height());
    labelActivityUnit->setContentsMargins(0, 0, 0, qMax(0, fmBig.descent() - fmUnit.descent()));
    QHBoxLayout* hAct = new QHBoxLayout();
    hAct->addStretch(1);
    hAct->addWidget(labelActivity);
    hAct->addSpacing(8);
    hAct->addWidget(labelActivityUnit);
    hAct->addStretch(1);
    pv->addLayout(hAct);
    labelActivityNote = new QLabel();
    labelActivityNote->setFont(UiStyle::captionFont());
    labelActivityNote->setAlignment(Qt::AlignCenter);
    labelActivityNote->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    labelActivityNote->setText("нет данных от прибора");
    pv->addWidget(labelActivityNote);

    // строка 3: замер активности
    buttonMeasure = new QPushButton();
    labelResult = new QLabel();
    labelResult->setTextInteractionFlags(Qt::TextSelectableByMouse);
    progress = new QProgressBar();
    progress->setMaximumWidth(140);
    progress->setTextVisible(false);
    progress->setRange(0, 1000);
    progress->hide();
    QHBoxLayout* hMeas = new QHBoxLayout();
    hMeas->setSpacing(6);
    hMeas->addWidget(buttonMeasure);
    hMeas->addWidget(progress);
    hMeas->addSpacing(12);
    hMeas->addWidget(labelResult, 1);
    g->addWidget(new QLabel("Замер:"), 3, 0);
    g->addLayout(hMeas, 3, 1);
    g->setRowStretch(4, 1); // строки - сверху, без растягивания по высоте вкладки
    g->setColumnStretch(1, 1);

    setButtonRunning(buttonBackground, false, backgroundButtonText());
    setButtonRunning(buttonMeasure, false, measureButtonText());

    connect(comboNuclide, SIGNAL(currentIndexChanged(int)), this, SLOT(onNuclideSelected(int)));
    connect(buttonAddNuclide, SIGNAL(clicked()), this, SLOT(onAddNuclide()));
    connect(editS, SIGNAL(editingFinished()), this, SLOT(onSensitivityEdited()));
    connect(buttonBackground, SIGNAL(clicked()), this, SLOT(onBackgroundClicked()));
    connect(buttonBackgroundReset, SIGNAL(clicked()), this, SLOT(onBackgroundReset()));
    connect(buttonMeasure, SIGNAL(clicked()), this, SLOT(onMeasureClicked()));

    fillNuclides();
    loadRefSource();
    connect(editRefA, &QLineEdit::editingFinished, this, [this]() { saveRefSource(); });
    connect(dateRef, &QDateTimeEdit::dateTimeChanged, this, [this]() { saveRefSource(); updateRefInfo(); });
    // множитель распада эталона «сейчас» меняется со временем (короткоживущие нуклиды)
    QTimer* refTimer = new QTimer(this);
    refTimer->setInterval(5000);
    connect(refTimer, &QTimer::timeout, this, [this]() { if(isVisible()) updateRefInfo(); });
    refTimer->start();
    refreshBackground();
}

QString WidgetActivityTab::backgroundButtonText() const
{
    return QString("Измерить фон (%1 с)").arg(calib->backgroundTimeSec());
}

QString WidgetActivityTab::measureButtonText() const
{
    return QString("Измерить активность (%1 с)").arg(calib->measureTimeSec());
}

void WidgetActivityTab::refreshTimes()
{
    if(!bgRunning)
    {
        buttonBackground->setText(backgroundButtonText());
    }
    if(!measAvg.isRunning())
    {
        buttonMeasure->setText(measureButtonText());
    }
}

bool WidgetActivityTab::isBusy() const
{
    return bgRunning || measAvg.isRunning() || fitAvg.isRunning();
}

void WidgetActivityTab::setButtonRunning(QPushButton *b, bool running, const QString &idleText)
{
    b->setStyleSheet(blueButtonStyle(running));
    b->setText(running ? "Стоп" : idleText);
    b->setFocusPolicy(Qt::NoFocus);
}

void WidgetActivityTab::fillNuclides()
{
    comboNuclide->blockSignals(true);
    comboNuclide->clear();
    for(int i = 0; i < calib->nuclideCount(); i++)
    {
        comboNuclide->addItem(calib->nuclide(i).name);
    }
    comboNuclide->setCurrentIndex(calib->currentNuclide());
    comboNuclide->blockSignals(false);
    const double s = calib->currentS();
    editS->setText(s > 0 ? QString::number(s, 'g', 6) : QString());
    editS->setPlaceholderText("не задан");
}

void WidgetActivityTab::onNuclideSelected(int index)
{
    if(measAvg.isRunning())
    {
        stopAll("Нуклид сменён, замер прерван");
    }
    if(fitAvg.isRunning())
    {
        finishFit(false, "Нуклид сменён, расчёт коэффициента прерван.");
    }
    calib->setCurrentNuclide(index);
    loadRefSource();
    const double s = calib->currentS();
    editS->setText(s > 0 ? QString::number(s, 'g', 6) : QString());
    refreshBackground();
    emit nuclideChanged();
}

void WidgetActivityTab::onAddNuclide()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, "Новый нуклид", "Название нуклида:", QLineEdit::Normal, QString(), &ok).trimmed();
    if(!ok || name.isEmpty())
    {
        return;
    }
    const int idx = calib->addNuclide(name, 0.0);
    fillNuclides();
    comboNuclide->setCurrentIndex(idx);
    editS->setFocus();
}

void WidgetActivityTab::onSensitivityEdited()
{
    if(editS->text().trimmed().isEmpty())
    {
        return;
    }
    bool ok = false;
    const double s = parseNumber(editS->text(), &ok);
    if(!ok || s <= 0)
    {
        QMessageBox::warning(this, "Коэффициент", "Коэффициент должен быть положительным числом, пА/МБк.");
        const double cur = calib->currentS();
        editS->setText(cur > 0 ? QString::number(cur, 'g', 6) : QString());
        return;
    }
    if(s != calib->currentS())
    {
        calib->setNuclideSensitivity(calib->currentNuclide(), s);
        refreshBackground();
        emit nuclideChanged();
    }
}

void WidgetActivityTab::refreshBackground()
{
    if(bgRunning)
    {
        return;
    }
    QStringList tip;
    for(int r = 2; r >= 0; r--)
    {
        tip << QString("%1: %2").arg(RWELLCalibration::rangeName(r))
               .arg(calib->backgroundMeasured(r) ? QString::number(calib->backgroundPA(r), 'g', 4) + " пА" : QString("не измерен"));
    }
    labelBackground->setToolTip("Фон без источника по диапазонам:\n" + tip.join("\n"));

    const int r = calib->activeRangeIndex();
    if(!calib->backgroundMeasured(r))
    {
        labelBackground->setText(calib->backgroundMeasured(0) || calib->backgroundMeasured(1) || calib->backgroundMeasured(2)
                                 ? QString("не измерен на диапазоне «%1»").arg(RWELLCalibration::rangeName(r))
                                 : QString("не измерен"));
        return;
    }
    double a = 0;
    if(calib->activityMBq(calib->backgroundPA(r), false, a))
    {
        QStringList missing;
        for(int rr = 2; rr >= 0; rr--)
        {
            if(!calib->backgroundMeasured(rr)) missing << RWELLCalibration::rangeName(rr);
        }
        labelBackground->setText(formatActivity(a, 3) + (missing.isEmpty() ? QString() : "  (не измерен: " + missing.join(", ") + ")"));
    }
    else
    {
        labelBackground->setText("измерен (задайте коэффициент нуклида)");
    }
}

void WidgetActivityTab::onBackgroundClicked()
{
    if(bgRunning)
    {
        finishBackground(false, "Замер фона остановлен");
        return;
    }
    if(measAvg.isRunning() || fitAvg.isRunning())
    {
        return;
    }
    // порядок: Низкая, Средняя, Высокая; затем возврат к исходной
    bgQueue = {2, 1, 0};
    bgOriginalRange = lastRange;
    bgPerRangeMs = calib->backgroundTimeSec() * 1000 / bgQueue.size();
    bgRunning = true;
    bgRange = -1;
    bgNotSettled.clear();
    bgTotalClock.start();
    setButtonRunning(buttonBackground, true, backgroundButtonText());
    buttonMeasure->setEnabled(false);
    buttonBackgroundReset->setEnabled(false);
    progressBg->setValue(0);
    progressBg->show();
    labelBackground->setText("идёт замер, источника в камере быть не должно...");
    labelBgMsg->setStyleSheet("color: rgb(110,110,110);");
    labelBgMsg->clear();
    bgWrongClock.invalidate();
    emit backgroundBusy(true);
}

void WidgetActivityTab::finishBackground(bool ok, const QString &message)
{
    bgRunning = false;
    bgQueue.clear();
    bgRange = -1;
    setButtonRunning(buttonBackground, false, backgroundButtonText());
    buttonMeasure->setEnabled(true);
    buttonBackgroundReset->setEnabled(true);
    progressBg->hide();
    if(bgOriginalRange >= 0 && bgOriginalRange != lastRange)
    {
        emit requestRange(bgOriginalRange);
    }
    emit backgroundBusy(false);
    refreshBackground();
    if(!ok)
    {
        // сообщение - в строку результата, чтобы его не затёр следующий кадр
        labelBgMsg->setText(message);
        labelBgMsg->setStyleSheet("color: rgb(200,110,20);");
    }
    else
    {
        labelBgMsg->setStyleSheet("color: rgb(110,110,110);");
        labelBgMsg->setText(bgNotSettled.isEmpty() ? QString("измерен на всех диапазонах")
                             : "измерен; сигнал не успокоился за 20 с на: " + bgNotSettled.join(", "));
    }
    emit backgroundChanged();
}

void WidgetActivityTab::onBackgroundReset()
{
    calib->resetBackground();
    refreshBackground();
    emit backgroundChanged();
}

void WidgetActivityTab::onMeasureClicked()
{
    if(measAvg.isRunning())
    {
        measAvg.stop();
        setButtonRunning(buttonMeasure, false, measureButtonText());
        progress->hide();
        buttonBackground->setEnabled(true);
        labelResult->setText("замер остановлен");
        return;
    }
    if(bgRunning || fitAvg.isRunning())
    {
        return;
    }
    if(calib->currentS() <= 0)
    {
        QMessageBox::warning(this, "Замер", "Для нуклида «" + calib->currentNuclideName() + "» не задан коэффициент.");
        return;
    }
    measAvg.start(calib->measureTimeSec() * 1000);
    setButtonRunning(buttonMeasure, true, measureButtonText());
    buttonBackground->setEnabled(false);
    progress->setValue(0);
    progress->show();
    labelResult->setText("идёт замер...");
}

void WidgetActivityTab::stopAll(const QString &reason)
{
    if(fitAvg.isRunning())
    {
        finishFit(false, QString());
    }
    if(bgRunning)
    {
        finishBackground(false, reason);
    }
    const bool meas = measAvg.isRunning();
    measAvg.stop();
    setButtonRunning(buttonMeasure, false, measureButtonText());
    buttonBackground->setEnabled(true);
    buttonMeasure->setEnabled(true);
    progress->hide();
    if(meas && !reason.isEmpty())
    {
        labelResult->setText(reason);
    }
}

void WidgetActivityTab::onFrame(int range, double rawCurrentPA, bool rangeSettling, bool activityValid, double shownActivityMBq)
{
    // расчёт коэффициента по эталону: ток за вычетом фона, накопление за время замера
    if(fitAvg.isRunning())
    {
        if(lastRange >= 0 && range != fitRange)
        {
            finishFit(false, "Диапазон сменился во время накопления, расчёт коэффициента прерван.");
        }
        else
        {
            progressFit->setValue(qMin(1000, fitAvg.elapsedMs() * 1000 / qMax(1, fitAvg.durationMs())));
            if(!rangeSettling && fitAvg.add(rawCurrentPA - (calib->backgroundMeasured(range) ? calib->backgroundPA(range) : 0.0)))
            {
                finishFit(true, QString());
            }
        }
    }
    if(range != lastRange)
    {
        lastRange = range;
        refreshBackground();
    }

    // текущая активность
    labelPanelNuclide->setText(calib->currentNuclideName());
    if(calib->currentS() <= 0)
    {
        labelActivity->clear();
        labelActivityUnit->clear();
        labelActivityNote->setText("задайте коэффициент нуклида");
    }
    else if(activityValid)
    {
        // МБк, от 1000 МБк - ГБк (обратно - ниже 950 МБк, чтобы единицы не мигали на границе).
        // Знаков после запятой: до 10 - 3, до 100 - 2, дальше - 1 (кБк здесь не используем:
        // около нуля единицы прыгали бы от шума)
        const double a = qAbs(shownActivityMBq);
        if(panelGBq ? a < 950.0 : a >= 1000.0)
        {
            panelGBq = !panelGBq;
        }
        const double v = panelGBq ? shownActivityMBq / 1000.0 : shownActivityMBq;
        const double av = qAbs(v);
        const QString num = QString::number(v, 'f', av < 10.0 ? 3 : (av < 100.0 ? 2 : 1));
        const QString unit = panelGBq ? "ГБк" : "МБк";
        labelActivity->setText(num);
        labelActivityUnit->setText(unit);
        // после обрыва связи - временная пометка вместо состояния фона (в карточке мало места)
        labelActivityNote->setText(!linkNote.isEmpty() ? linkNote
                                   : QString(calib->backgroundMeasured(range) ? "фон вычтен" : "фон не измерен"));
    }

    // замер фона: по очереди на каждой чувствительности
    if(bgRunning)
    {
        if(bgRange < 0)
        {
            if(bgQueue.isEmpty())
            {
                finishBackground(true, QString());
                return;
            }
            bgRange = bgQueue.takeFirst();
            bgOnRange = false;
            bgSum = 0;
            bgCount = 0;
            bgRangeClock.start();
            bgLastRequestMs = 0;
            labelBackground->setText(QString("замер фона: %1...").arg(RWELLCalibration::rangeName(bgRange)));
            if(range != bgRange)
            {
                emit requestRange(bgRange);
            }
            return;
        }
        if(!bgOnRange)
        {
            if(range == bgRange)
            {
                bgOnRange = true;
                bgMeasuring = false;
                settle.start();
                labelBackground->setText(QString("замер фона: %1, ожидание успокоения сигнала...").arg(RWELLCalibration::rangeName(bgRange)));
            }
            else if(bgRangeClock.elapsed() > kSwitchTimeoutMs)
            {
                finishBackground(false, QString("Прибор не переключился на диапазон «%1» за %2 с, замер фона прерван")
                                 .arg(RWELLCalibration::rangeName(bgRange)).arg(kSwitchTimeoutMs / 1000));
            }
            else if(bgRangeClock.elapsed() - bgLastRequestMs > 1000)
            {
                bgLastRequestMs = bgRangeClock.elapsed();
                emit requestRange(bgRange); // повтор команды раз в секунду
            }
            return;
        }
        if(range != bgRange)
        {
            // прибор прислал другую чувствительность: короткий сбой пропускаем, долгий - прерываем
            if(!bgWrongClock.isValid())
            {
                bgWrongClock.start();
            }
            if(bgWrongClock.elapsed() > kWrongRangeMs)
            {
                finishBackground(false, QString("Чувствительность сменилась во время замера (%1 -> %2), замер фона прерван")
                                 .arg(RWELLCalibration::rangeName(bgRange)).arg(RWELLCalibration::rangeName(range)));
            }
            return;
        }
        bgWrongClock.invalidate();
        if(!bgMeasuring)
        {
            // ждём, пока сигнал успокоится после переключения чувствительности
            if(settle.add(rawCurrentPA))
            {
                bgMeasuring = true;
                bgRangeClock.restart();
                if(settle.isTimedOut())
                {
                    bgNotSettled << RWELLCalibration::rangeName(bgRange);
                }
                labelBackground->setText(QString("замер фона: %1...").arg(RWELLCalibration::rangeName(bgRange)));
            }
            return;
        }
        bgSum += rawCurrentPA;
        bgCount++;
        const int done = 3 - bgQueue.size() - 1;
        progressBg->setValue(qMin(1000, static_cast<int>((done + qMin<qint64>(bgRangeClock.elapsed(), bgPerRangeMs) / static_cast<double>(bgPerRangeMs)) * 1000 / 3)));
        if(bgRangeClock.elapsed() >= bgPerRangeMs && bgCount > 0)
        {
            calib->setBackgroundPA(bgRange, bgSum / bgCount);
            emit backgroundChanged(); // сервисная таблица обновляется сразу
            bgRange = -1; // следующая чувствительность
        }
        return;
    }

    // замер активности
    if(!measAvg.isRunning())
    {
        return;
    }
    progress->setValue(qMin(1000, measAvg.elapsedMs() * 1000 / qMax(1, measAvg.durationMs())));
    if(rangeSettling)
    {
        return;
    }
    double a = 0;
    calib->activityMBq(rawCurrentPA, true, a);
    if(measAvg.add(a))
    {
        setButtonRunning(buttonMeasure, false, measureButtonText());
        buttonBackground->setEnabled(true);
        progress->hide();
        labelResult->setStyleSheet(QString());
        labelResult->setText(QString("%1 ± %2 (СКО), %3: %4 с, %5 точек%6")
                             .arg(formatActivity(measAvg.average(), 5))
                             .arg(formatActivity(measAvg.sd(), 2))
                             .arg(calib->currentNuclideName())
                             .arg(calib->measureTimeSec())
                             .arg(measAvg.count())
                             .arg(calib->backgroundMeasured(range) ? ", фон вычтен" : ", фон не измерен"));
        labelResult->setToolTip(QString("СКО — разброс отдельных отсчётов за время замера.\nПогрешность среднего (СКО/√N): %1")
                                .arg(formatActivity(measAvg.sem(), 2)));
    }
}

void WidgetActivityTab::onFitSClicked()
{
    if(fitAvg.isRunning())
    {
        finishFit(false, QString());
        return;
    }
    if(bgRunning || measAvg.isRunning())
    {
        return;
    }
    bool ok = false;
    const double ref = parseNumber(editRefA->text(), &ok);
    if(!ok || ref <= 0)
    {
        QMessageBox::warning(this, "Коэффициент нуклида", "Введите активность образцового источника, МБк (больше нуля).");
        return;
    }
    saveRefSource();
    // период полураспада: из библиотеки или введённый ранее для этого нуклида
    double t12 = refHalfLifeSec();
    if(t12 <= 0)
    {
        QMessageBox box(QMessageBox::Question, "Коэффициент нуклида",
                        QString("Период полураспада нуклида «%1» неизвестен — активность эталона нельзя пересчитать на время замера.")
                        .arg(calib->currentNuclideName()), QMessageBox::NoButton, this);
        QPushButton* bEnter = box.addButton("Ввести T½…", QMessageBox::AcceptRole);
        QPushButton* bNo = box.addButton("Без учёта распада", QMessageBox::DestructiveRole);
        box.addButton("Отмена", QMessageBox::RejectRole);
        box.exec();
        if(box.clickedButton() == bEnter)
        {
            bool okT = false;
            const double hours = QInputDialog::getDouble(this, "Период полураспада",
                                                         QString("T½ нуклида «%1», часы:").arg(calib->currentNuclideName()),
                                                         1.0, 1e-4, 1e7, 4, &okT);
            if(!okT)
            {
                return;
            }
            t12 = hours * 3600.0;
            QSettings().setValue(QString("RefSource/%1/halfLifeSec").arg(calib->currentNuclideName()), t12);
            updateRefInfo();
        }
        else if(box.clickedButton() != bNo)
        {
            return;
        }
    }
    fitHalfLife = t12;
    fitRefWhen = dateRef->dateTime();
    fitStartWall = QDateTime::currentDateTime();
    // усреднение за то же время, что и замер активности: короткое окно на слабом эталоне даёт шумный коэффициент
    fitRef = ref;
    fitRange = lastRange;
    QSettings().setValue("Fit/seconds", spinFit->value());
    fitAvg.start(spinFit->value() * 1000);
    setButtonRunning(buttonFitS, true, "Рассчитать");
    buttonFitS->setToolTip(QString("Идёт накопление тока %1 с. Нажмите, чтобы остановить.").arg(spinFit->value()));
    editRefA->setEnabled(false);
    dateRef->setEnabled(false);
    spinFit->setEnabled(false);
    buttonMeasure->setEnabled(false);
    buttonBackground->setEnabled(false);
    progressFit->setValue(0);
    progressFit->show();
}

void WidgetActivityTab::finishFit(bool ok, const QString &message)
{
    fitAvg.stop();
    buttonFitS->setStyleSheet(QString());
    buttonFitS->setText("Рассчитать");
    buttonFitS->setToolTip(editRefA->toolTip());
    editRefA->setEnabled(true);
    dateRef->setEnabled(true);
    spinFit->setEnabled(true);
    buttonMeasure->setEnabled(true);
    buttonBackground->setEnabled(true);
    progressFit->hide();
    if(!ok)
    {
        if(!message.isEmpty())
        {
            QMessageBox::warning(this, "Коэффициент нуклида", message);
        }
        return;
    }
    if(fitAvg.count() < 5)
    {
        QMessageBox::warning(this, "Коэффициент нуклида", "Слишком мало данных за время накопления. Проверьте связь с прибором.");
        return;
    }
    const double i = fitAvg.average();
    if(i <= 0)
    {
        QMessageBox::warning(this, "Коэффициент нуклида", QString("Ток за вычетом фона %1 пА - не положительный. Проверьте источник и фон.").arg(i, 0, 'g', 5));
        return;
    }
    // активность эталона за время накопления: A0 на дату, средняя по интервалу [начало, конец] накопления
    const QDateTime endWall = QDateTime::currentDateTime();
    double aRef = fitRef;
    QString decayText = "Распад не учитывался.";
    if(fitHalfLife > 0)
    {
        const double lambda = std::log(2.0) / fitHalfLife;
        const double t1 = fitRefWhen.msecsTo(fitStartWall) / 1000.0;
        const double t2 = fitRefWhen.msecsTo(endWall) / 1000.0;
        const double dt = t2 - t1;
        double factor;
        if(lambda * dt < 1e-6)
        {
            factor = std::exp(-lambda * 0.5 * (t1 + t2));
        }
        else
        {
            factor = (std::exp(-lambda * t1) - std::exp(-lambda * t2)) / (lambda * dt);
        }
        aRef = fitRef * factor;
        const double tMid = 0.5 * (t1 + t2);
        const QString since = tMid >= 0 ? "прошло " + WidgetHalfLifeTab::formatDuration(tMid, 4)
                                        : "до даты эталона ещё " + WidgetHalfLifeTab::formatDuration(-tMid, 4);
        decayText = QString("Эталон: %1 на %2; T½ = %3; к середине накопления %4.\n"
                            "Активность за время накопления: %5 (множитель %6).")
                    .arg(formatActivity(fitRef, 6)).arg(fitRefWhen.toString("dd.MM.yyyy HH:mm"))
                    .arg(WidgetHalfLifeTab::formatDuration(fitHalfLife, 5)).arg(since)
                    .arg(formatActivity(aRef, 6)).arg(QString::number(factor, 'f', 6));
        if(factor < 1e-3 || factor > 1e3)
        {
            decayText += "\nВнимание: множитель очень большой или очень малый — проверьте дату эталона.";
        }
    }
    const double sNew = i / aRef;
    const double sOld = calib->currentS();
    const double relSem = fitAvg.sem() / i * 100.0;
    if(QMessageBox::question(this, "Коэффициент нуклида",
                             QString("Нуклид «%1».\nТок за вычетом фона: %2 пА\n(среднее за %3 с, %4 точек; СКО среднего %5 %)\n%6\n\n"
                                     "Коэффициент: %7 → %8 пА/МБк\n%9Применить?")
                             .arg(calib->currentNuclideName()).arg(i, 0, 'g', 6)
                             .arg(fitAvg.durationMs() / 1000).arg(fitAvg.count()).arg(relSem, 0, 'f', relSem < 0.1 ? 3 : 2)
                             .arg(decayText)
                             .arg(sOld > 0 ? QString::number(sOld, 'g', 6) : QString("не задан"))
                             .arg(sNew, 0, 'g', 6)
                             .arg(calib->backgroundMeasured(fitRange) ? QString() : QString("Внимание: фон не измерен.\n\n")))
            != QMessageBox::Yes)
    {
        return;
    }
    calib->setNuclideSensitivity(calib->currentNuclide(), sNew);
    editS->setText(QString::number(sNew, 'g', 6));
    refreshBackground();
    emit nuclideChanged();
}

void WidgetActivityTab::showEvent(QShowEvent *e)
{
    if(spinFit && spinFit->isEnabled())
    {
        spinFit->setValue(QSettings().value("Fit/seconds", spinFit->value()).toInt());
    }
    QWidget::showEvent(e);
}

void WidgetActivityTab::selectNuclideByName(const QString &name)
{
    int idx = -1;
    for(int i = 0; i < calib->nuclideCount(); i++)
    {
        if(calib->nuclide(i).name.compare(name, Qt::CaseInsensitive) == 0)
        {
            idx = i;
            break;
        }
    }
    if(idx < 0)
    {
        if(QMessageBox::question(this, "Нуклид", QString("Нуклида «%1» нет в списке. Добавить?\n"
                                                         "Коэффициент S для него нужно будет задать.").arg(name)) != QMessageBox::Yes)
        {
            return;
        }
        idx = calib->addNuclide(name, 0.0);
        fillNuclides();
    }
    comboNuclide->setCurrentIndex(idx); // дальше - onNuclideSelected
    if(calib->currentNuclide() != idx)
    {
        onNuclideSelected(idx);
    }
}

void WidgetActivityTab::loadRefSource()
{
    if(!dateRef)
    {
        return;
    }
    const QString key = "RefSource/" + calib->currentNuclideName();
    QSettings st;
    const QSignalBlocker b1(editRefA), b2(dateRef);
    const double a = st.value(key + "/activity", 0.0).toDouble();
    editRefA->setText(a > 0 ? QString::number(a, 'g', 8) : QString());
    const QDateTime when = st.value(key + "/when").toDateTime();
    dateRef->setDateTime(when.isValid() ? when : QDateTime::currentDateTime());
    updateRefInfo();
}

void WidgetActivityTab::saveRefSource()
{
    if(!dateRef || calib->currentNuclideName().isEmpty())
    {
        return;
    }
    const QString key = "RefSource/" + calib->currentNuclideName();
    QSettings st;
    bool ok = false;
    const double a = parseNumber(editRefA->text(), &ok);
    if(ok && a > 0)
    {
        st.setValue(key + "/activity", a);
    }
    st.setValue(key + "/when", dateRef->dateTime());
}

double WidgetActivityTab::refHalfLifeSec() const
{
    const double lib = WidgetHalfLifeTab::halfLifeSeconds(calib->currentNuclideName());
    if(lib > 0)
    {
        return lib;
    }
    return QSettings().value(QString("RefSource/%1/halfLifeSec").arg(calib->currentNuclideName()), 0.0).toDouble();
}

void WidgetActivityTab::updateRefInfo()
{
    if(!labelRefInfo)
    {
        return;
    }
    const double t12 = refHalfLifeSec();
    if(t12 <= 0)
    {
        labelRefInfo->setText("T½ неизвестен");
        labelRefInfo->setToolTip("Нуклида нет в библиотеке: T½ будет запрошен при расчёте");
        return;
    }
    const bool fromLib = WidgetHalfLifeTab::halfLifeSeconds(calib->currentNuclideName()) > 0;
    const double age = dateRef->dateTime().msecsTo(QDateTime::currentDateTime()) / 1000.0;
    const double factor = std::exp(-std::log(2.0) * age / t12);
    labelRefInfo->setText(QString("T½ %1, сейчас ×%2").arg(WidgetHalfLifeTab::formatDuration(t12, 4))
                          .arg(QString::number(factor, 'g', 4).replace('.', ',')));
    labelRefInfo->setToolTip(QString("T½ %1. Множитель — доля активности эталона, оставшаяся на текущий момент.")
                             .arg(fromLib ? "из библиотеки DDEP (вкладка «Нуклид по T½»)" : "введён вручную"));
}

void WidgetActivityTab::setLinkNote(const QString &note, bool clearValue)
{
    if(clearValue && labelActivity)
    {
        labelActivity->clear();      // старое значение не выдаём за текущее
        labelActivityUnit->clear();
    }
    const bool changed = note != linkNote;
    linkNote = note;
    // без связи кадров нет - пометку показываем сразу
    if(changed && !note.isEmpty() && labelActivityNote)
    {
        labelActivityNote->setText(note);
    }
}
