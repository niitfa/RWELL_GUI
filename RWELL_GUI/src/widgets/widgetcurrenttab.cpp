#include "widgetcurrenttab.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QFont>
#include <QFontMetrics>
#include "units.h"
#include "uistyle.h"
#include <QCheckBox>
#include <QFrame>
#include <QSettings>
#include <QShowEvent>

namespace {
QString buttonStyle(bool running)
{
    const QString c = running ? "rgb(230,140,30)" : "rgb(60,120,230)";
    const QString b = running ? "rgb(200,110,20)" : "rgb(50,100,210)";
    return "QPushButton { border: 1px solid " + b + "; border-radius: 6px;"
           " background-color: " + c + "; color: white; padding: 0px 12px; min-height: 26px; }"
           "QPushButton:disabled { background-color: rgb(200,200,200); border-color: rgb(180,180,180); }";
}
// порядок строк в таблице: Низкая, Средняя, Высокая (коды прибора 2, 1, 0)
const int kRowRange[RWELLCalibration::kRanges] = {2, 1, 0};
}

WidgetCurrentTab::WidgetCurrentTab(RWELLCalibration *calibration, QWidget *parent)
    : QWidget(parent), calib(calibration)
{
    QFont font;
    font.setFamily("Inter");
    font.setPixelSize(15);
    setFont(font);

    // две колонки: слева таблица и текущие значения, справа замер фона и настройки.
    // Вкладка должна помещаться без прокрутки: не выше ~200 пикс., не шире ~980 пикс.
    QVBoxLayout* outer = new QVBoxLayout(this);
    outer->setContentsMargins(8, 6, 8, 6);
    outer->setSpacing(4);
    QHBoxLayout* top = new QHBoxLayout();
    top->setSpacing(0);
    outer->addLayout(top);
    QVBoxLayout* left = new QVBoxLayout();
    left->setSpacing(6);

    // таблица: k и фон по чувствительностям
    QGridLayout* g = new QGridLayout();
    g->setHorizontalSpacing(10);
    g->setVerticalSpacing(4);
    // заголовки колонок - мелкие серые, как в окне настроек RSCAN DOSE (uistyle.h)
    auto head = [&](const QString& text, int col, const QString& tip = QString()) {
        QLabel* l = new QLabel(text);
        l->setFont(UiStyle::captionFont());
        l->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
        l->setToolTip(tip);
        g->addWidget(l, 0, col);
    };
    head("Диапазон", 1);
    head("k, пА/отсч.", 2);
    head("отсч. на 1 пА", 3, "Для справки: сколько отсчётов АЦП даёт 1 пА (1 / k)");
    head("Эталон, пА", 4);
    head("Фон, пА", 6);
    for(int row = 0; row < RWELLCalibration::kRanges; row++)
    {
        const int r = kRowRange[row];
        labelRangeMark[r] = new QLabel();
        labelRangeMark[r]->setFixedWidth(14);
        editK[r] = new QLineEdit();
        // ширина - под k узкого диапазона целиком (вида 0.000124605)
        editK[r]->setFixedWidth(QFontMetrics(editK[r]->font()).horizontalAdvance("0.0000000000") + 30);
        editK[r]->setProperty("range", r);
        editK[r]->setToolTip("Цена отсчёта: ток на один отсчёт АЦП, пА/отсч.");
        editRef[r] = new QLineEdit();
        editRef[r]->setFixedWidth(QFontMetrics(font).horizontalAdvance("0000000.0") + 24); // ток эталона целиком, вида 495800
        editRef[r]->setPlaceholderText("ток");
        editRef[r]->setToolTip("Ток лабораторного источника, пА. Подайте его на вход и нажмите «Подогнать k»: "
                               "ток за вычетом фона усредняется за время подгонки (справа), "
                               "k пересчитается так, чтобы среднее было равно эталону.");
        buttonFit[r] = new QPushButton("Подогнать");
        buttonFit[r]->setProperty("range", r);
        buttonFit[r]->setFocusPolicy(Qt::NoFocus);
        labelBg[r] = new QLabel();
        labelBg[r]->setMinimumWidth(70);
        labelBg[r]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        labelBgWhen[r] = new QLabel();
        labelBgWhen[r]->setStyleSheet("color: rgb(110,110,110);");
        buttonBgReset[r] = new QPushButton("×");
        buttonBgReset[r]->setToolTip("Сбросить фон этого диапазона");
        buttonBgReset[r]->setFixedWidth(30);
        buttonBgReset[r]->setProperty("range", r);
        buttonBgReset[r]->setFocusPolicy(Qt::NoFocus);
        g->addWidget(labelRangeMark[r], row + 1, 0);
        g->addWidget(new QLabel(RWELLCalibration::rangeName(r)), row + 1, 1);
        g->addWidget(editK[r], row + 1, 2);
        labelInv[r] = new QLabel();
        labelInv[r]->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
        labelInv[r]->setMinimumWidth(70);
        labelInv[r]->setToolTip("Отсчётов АЦП на 1 пА: 1 / k");
        g->addWidget(labelInv[r], row + 1, 3);
        g->addWidget(editRef[r], row + 1, 4);
        g->addWidget(buttonFit[r], row + 1, 5);
        g->addWidget(labelBg[r], row + 1, 6);
        g->addWidget(buttonBgReset[r], row + 1, 7);
        connect(buttonFit[r], SIGNAL(clicked()), this, SLOT(onFitClicked()));
        connect(editK[r], SIGNAL(editingFinished()), this, SLOT(onKEdited()));
        connect(buttonBgReset[r], SIGNAL(clicked()), this, SLOT(onBgReset()));
    }
    left->addLayout(g);

    // текущие значения - три плитки: подпись мелко сверху, число крупно; числа вправо в полях
    // постоянной ширины, единицы отдельно - не скачут
    QHBoxLayout* live = new QHBoxLayout();
    live->setSpacing(8);
    const QFont valueFont = UiStyle::font(20, true);
    const int numW = QFontMetrics(valueFont).horizontalAdvance("−00000000") + 6;
    labelLiveCounts = new QLabel("—");
    labelLiveI = new QLabel("—");
    labelLiveNet = new QLabel("—");
    labelLiveIUnit = new QLabel("пА");
    labelLiveNetUnit = new QLabel("пА");
    auto tile = [&](const QString& title, QLabel* value, QLabel* unit, const QString& tip) {
        QFrame* f = new QFrame();
        f->setObjectName("liveTile");
        f->setStyleSheet(UiStyle::card("QFrame#liveTile"));
        f->setToolTip(tip);
        QVBoxLayout* v = new QVBoxLayout(f);
        v->setContentsMargins(10, 4, 10, 6);
        v->setSpacing(0);
        QLabel* t = new QLabel(title);
        t->setFont(UiStyle::captionFont());
        t->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
        v->addWidget(t);
        QHBoxLayout* h = new QHBoxLayout();
        h->setSpacing(4);
        value->setFont(valueFont);
        value->setStyleSheet(UiStyle::label());
        // число и единицы - на одной базовой линии: обе надписи высотой с число, прижаты к низу,
        // единицы приподняты на разницу «хвостов» шрифтов (как в карточке активности)
        const QFontMetrics fmV(valueFont);
        value->setAlignment(Qt::AlignRight | Qt::AlignBottom);
        value->setFixedWidth(numW);
        value->setFixedHeight(fmV.height());
        h->addWidget(value, 0, Qt::AlignBottom);
        if(unit)
        {
            const QFont unitFont = UiStyle::font(15, true);
            const QFontMetrics fmU(unitFont);
            unit->setFont(unitFont);
            unit->setStyleSheet(UiStyle::label());
            unit->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
            unit->setFixedWidth(fmU.horizontalAdvance("мкА") + 4);
            unit->setFixedHeight(fmV.height());
            unit->setContentsMargins(0, 0, 0, qMax(0, fmV.descent() - fmU.descent()));
            h->addWidget(unit, 0, Qt::AlignBottom);
        }
        v->addLayout(h);
        live->addWidget(f);
    };
    tile("Код АЦП", labelLiveCounts, nullptr, "Код АЦП текущего диапазона");
    tile("Ток", labelLiveI, labelLiveIUnit, "Ток без вычета фона");
    tile("Ток без фона", labelLiveNet, labelLiveNetUnit, "Ток за вычетом фона текущего диапазона");
    live->addStretch(1);
    left->addSpacing(4);
    left->addLayout(live);
    left->addStretch(1);
    top->addLayout(left);
    top->addSpacing(20);

    // замер фона на текущей чувствительности, длительности замеров, пределы АЦП
    QVBoxLayout* right = new QVBoxLayout();
    right->setSpacing(6);
    QHBoxLayout* hBg = new QHBoxLayout();
    hBg->setSpacing(6);
    buttonBg = new QPushButton();
    spinBgTime = new QSpinBox();
    spinBgTime->setRange(5, 3600);
    spinBgTime->setValue(60);
    spinBgTime->setSuffix(" с");
    spinBgTime->setToolTip("Время замера после успокоения сигнала");
    progress = new QProgressBar();
    progress->setRange(0, 1000);
    progress->setTextVisible(false);
    progress->setMaximumWidth(120);
    progress->hide();
    hBg->addWidget(buttonBg);
    hBg->addWidget(spinBgTime);
    hBg->addWidget(progress);
    hBg->addStretch(1);
    right->addLayout(hBg);
    buttonBg->setToolTip("Фон на отмеченных диапазонах, по очереди; диапазон переключается автоматически, "
                         "после замера возвращается исходный.");
    // диапазоны, на которых мерить фон
    QHBoxLayout* hRanges = new QHBoxLayout();
    hRanges->setSpacing(10);
    hRanges->addWidget(new QLabel("Диапазоны:"));
    const int order[3] = { 2, 1, 0 }; // широкий, средний, узкий
    for(int i = 0; i < 3; i++)
    {
        const int r = order[i];
        checkBgRange[r] = new QCheckBox(RWELLCalibration::rangeName(r));
        checkBgRange[r]->setChecked(QSettings().value(QString("Background/range%1").arg(r), true).toBool());
        connect(checkBgRange[r], &QCheckBox::toggled, this, [r](bool on) { QSettings().setValue(QString("Background/range%1").arg(r), on); });
        hRanges->addWidget(checkBgRange[r]);
    }
    hRanges->addStretch(1);
    right->addLayout(hRanges);
    labelBgStatus = new QLabel("Фон на отмеченных диапазонах");
    labelBgStatus->setWordWrap(true);
    labelBgStatus->setMaximumWidth(420);
    // высота - постоянная, под 3 строки: высота вкладки не меняется, когда текст удлиняется во время замера
    labelBgStatus->setFixedHeight(QFontMetrics(font).lineSpacing() * 3 + 2);
    labelBgStatus->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    labelBgStatus->setStyleSheet("color: rgb(110,110,110);");
    right->addWidget(labelBgStatus);
    // время накопления при подгонке k (общее с расчётом коэффициента на вкладке «Активность»)
    QHBoxLayout* hFit = new QHBoxLayout();
    hFit->setSpacing(6);
    hFit->addWidget(new QLabel("Время подгонки k:"));
    spinFit = new QSpinBox();
    spinFit->setRange(3, 600);
    spinFit->setSuffix(" с");
    spinFit->setValue(QSettings().value("Fit/seconds", 10).toInt());
    spinFit->setToolTip("Время накопления тока при подгонке k по эталону");
    connect(spinFit, QOverload<int>::of(&QSpinBox::valueChanged), this, [](int v) { QSettings().setValue("Fit/seconds", v); });
    hFit->addWidget(spinFit);
    hFit->addStretch(1);
    right->addLayout(hFit);
    // инверсия знака, насыщение АЦП и длительности замеров - в окне настроек (раздел «Измерение»): подсказкой на вкладке
    setToolTip("Инверсия знака, насыщение АЦП и длительности замеров - в настройках (шестерёнка).");
    labelLegacy = new QLabel("k пересчитаны из старых Бк/отсч., ток условный: откалибруйте k по источнику тока");
    labelLegacy->setStyleSheet("color: rgb(200,110,20);");
    right->addStretch(1);
    top->addLayout(right, 1);
    // предупреждение о старых коэффициентах - во всю ширину под таблицей (только пока k не откалиброваны)
    outer->addWidget(labelLegacy);

    setButtonRunning(false);
    connect(buttonBg, SIGNAL(clicked()), this, SLOT(onBgClicked()));
    refreshTable();
}


void WidgetCurrentTab::setButtonRunning(bool running)
{
    buttonBg->setStyleSheet(buttonStyle(running));
    buttonBg->setText(running ? "Стоп" : "Измерить фон");
    buttonBg->setFocusPolicy(Qt::NoFocus);
}

void WidgetCurrentTab::refreshTable()
{
    for(int r = 0; r < RWELLCalibration::kRanges; r++)
    {
        if(!editK[r]->hasFocus())
        {
            editK[r]->setText(QString::number(calib->k(r) * 1e12, 'g', 6));
        }
        const double kpa = calib->k(r) * 1e12;
        labelInv[r]->setText(kpa > 0 ? QString::number(1.0 / kpa, 'g', 5) : QString("—"));
        labelBg[r]->setText(calib->backgroundMeasured(r) ? formatCurrent(calib->backgroundPA(r)) : QString("—"));
        labelBg[r]->setToolTip(!calib->backgroundMeasured(r) ? QString("Фон не измерен")
                               : (calib->backgroundWhen(r).isEmpty() ? QString() : "Измерен " + calib->backgroundWhen(r)));
    }
    labelLegacy->setVisible(calib->kFromLegacy());
}

void WidgetCurrentTab::onKEdited()
{
    QLineEdit* e = qobject_cast<QLineEdit*>(sender());
    if(!e)
    {
        return;
    }
    const int r = e->property("range").toInt();
    QString t = e->text().trimmed();
    t.replace(',', '.');
    bool ok = false;
    const double vp = t.toDouble(&ok);    // пА/отсч.
    if(!ok || vp <= 0)
    {
        QMessageBox::warning(this, "Коэффициент k", "k должен быть положительным числом, пА/отсч.");
        e->setText(QString::number(calib->k(r) * 1e12, 'g', 6));
        return;
    }
    const double v = vp * 1e-12;          // хранится в А/отсч.
    if(qAbs(v - calib->k(r)) > 1e-9 * qAbs(v))
    {
        calib->setK(r, v);
        refreshTable();
        emit calibrationChanged();
    }
}

void WidgetCurrentTab::onBgClicked()
{
    if(bgRunning)
    {
        stopAll("Замер фона остановлен");
        return;
    }
    if(fitAvg.isRunning())
    {
        return;
    }
    bgQueue.clear();
    for(int r : { 2, 1, 0 }) // широкий, средний, узкий
    {
        if(checkBgRange[r]->isChecked()) bgQueue << r;
    }
    if(bgQueue.isEmpty())
    {
        labelBgStatus->setText("Отметьте хотя бы один диапазон");
        return;
    }
    bgRunning = true;
    bgTotal = bgQueue.size();
    bgOriginalRange = currentRange;
    bgResults.clear();
    setButtonRunning(true);
    progress->setValue(0);
    progress->show();
    for(int r = 0; r < RWELLCalibration::kRanges; r++) checkBgRange[r]->setEnabled(false);
    emit backgroundBusy(true);
    nextBgRange();
}

void WidgetCurrentTab::onBgReset()
{
    QPushButton* b = qobject_cast<QPushButton*>(sender());
    if(!b)
    {
        return;
    }
    calib->resetBackground(b->property("range").toInt());
    refreshTable();
    emit calibrationChanged();
}

void WidgetCurrentTab::stopAll(const QString &reason)
{
    if(fitAvg.isRunning())
    {
        finishFit(false, reason.isEmpty() ? QString() : "Подгонка k прервана");
    }
    finishBg(false, reason);
}

void WidgetCurrentTab::onFrame(int range, int counts, double currentPA)
{
    for(int r = 0; r < RWELLCalibration::kRanges; r++)
    {
        labelRangeMark[r]->setText(r == range ? "▶" : "");
    }
    const double net = currentPA - (calib->backgroundMeasured(range) ? calib->backgroundPA(range) : 0.0);
    labelLiveCounts->setText(QString::number(counts));
    QString n, u;
    formatCurrentParts(currentPA, n, u);
    labelLiveI->setText(n);
    labelLiveIUnit->setText(u);
    if(calib->backgroundMeasured(range))
    {
        formatCurrentParts(net, n, u);
        labelLiveNet->setText(n);
        labelLiveNetUnit->setText(u);
        labelLiveNet->setToolTip(QString());
    }
    else
    {
        labelLiveNet->setText("—");
        labelLiveNetUnit->setText(QString());
        labelLiveNet->setToolTip("Фон этого диапазона не измерен");
    }

    // подгонка k: накопление тока за вычетом фона за время замера
    currentRange = range;
    if(fitAvg.isRunning())
    {
        if(range != fitRange)
        {
            finishFit(false, "Диапазон сменился, подгонка k прервана");
        }
        else
        {
            progress->setValue(qMin(1000, fitAvg.elapsedMs() * 1000 / qMax(1, fitAvg.durationMs())));
            if(fitAvg.add(net))
            {
                finishFit(true, QString());
            }
        }
    }
    for(int r = 0; r < RWELLCalibration::kRanges; r++)
    {
        buttonFit[r]->setEnabled(r == range && !bgRunning && (!fitAvg.isRunning() || r == fitRange));
    }

    if(!bgRunning)
    {
        return;
    }
    const QString name = RWELLCalibration::rangeName(bgRange);
    if(!bgOnRange)
    {
        // ждём переключения прибора на нужный диапазон; команда повторяется раз в секунду, не дольше 10 с
        if(range == bgRange)
        {
            bgOnRange = true;
            settle.start();
            labelBgStatus->setText(QString("Фон, %1: ожидание успокоения сигнала...").arg(name));
        }
        else if(bgSwitchClock.elapsed() > 10000)
        {
            stopAll(QString("Прибор не переключился на диапазон «%1», замер фона прерван").arg(name));
        }
        else if(bgSwitchClock.elapsed() - bgLastRequestMs > 1000)
        {
            bgLastRequestMs = bgSwitchClock.elapsed();
            emit requestRange(bgRange);
        }
        return;
    }
    if(range != bgRange)
    {
        stopAll("Диапазон сменился во время замера, замер фона прерван");
        return;
    }
    const int done = bgTotal - bgQueue.size() - 1;
    if(!settle.isSettled())
    {
        progress->setValue(done * 1000 / bgTotal);
        if(settle.add(currentPA))
        {
            bgAvg.start(spinBgTime->value() * 1000);
            labelBgStatus->setText(QString("Фон, %1: %2").arg(name)
                                   .arg(settle.isTimedOut() ? "сигнал не успокоился за 20 с, замер идёт как есть..." : "идёт замер..."));
        }
        return;
    }
    progress->setValue(qMin(1000, (done * 1000 + bgAvg.elapsedMs() * 1000 / qMax(1, bgAvg.durationMs())) / bgTotal));
    if(bgAvg.add(currentPA))
    {
        calib->setBackgroundPA(bgRange, bgAvg.average());
        bgResults << QString("%1 %2 пА (СКО %3)%4").arg(name).arg(bgAvg.average(), 0, 'g', 5).arg(bgAvg.sd(), 0, 'g', 3)
                     .arg(settle.isTimedOut() ? ", не успокоился" : "");
        refreshTable();
        emit calibrationChanged();
        if(bgQueue.isEmpty())
        {
            finishBg(true, QString());
        }
        else
        {
            nextBgRange();
        }
    }
}

void WidgetCurrentTab::onFitClicked()
{
    QPushButton* b = qobject_cast<QPushButton*>(sender());
    if(!b)
    {
        return;
    }
    const int r = b->property("range").toInt();
    if(fitAvg.isRunning())
    {
        finishFit(false, "Подгонка k остановлена");
        return;
    }
    if(bgRunning || r != currentRange)
    {
        return;
    }
    QString t = editRef[r]->text().trimmed();
    t.replace(',', '.');
    bool ok = false;
    const double ref = t.toDouble(&ok);
    if(!ok || ref == 0)
    {
        QMessageBox::warning(this, "Подгонка k", "Введите ток эталона, пА (не ноль).");
        return;
    }
    fitRange = r;
    fitRefPA = ref;
    QSettings().setValue("Fit/seconds", spinFit->value());
    fitAvg.start(spinFit->value() * 1000);
    spinFit->setEnabled(false);
    buttonFit[r]->setStyleSheet(buttonStyle(true));
    buttonFit[r]->setText("Стоп");
    buttonBg->setEnabled(false);
    editRef[r]->setEnabled(false);
    progress->setValue(0);
    progress->show();
    labelBgStatus->setText(QString("Подгонка k (%1): накопление %2 с...").arg(RWELLCalibration::rangeName(r)).arg(spinFit->value()));
}

void WidgetCurrentTab::finishFit(bool ok, const QString &message)
{
    fitAvg.stop();
    const int r = fitRange;
    if(r >= 0)
    {
        buttonFit[r]->setStyleSheet(QString());
        buttonFit[r]->setText("Подогнать");
        editRef[r]->setEnabled(true);
    }
    buttonBg->setEnabled(true);
    spinFit->setEnabled(true);
    progress->hide();
    if(!ok || r < 0)
    {
        labelBgStatus->setText(message);
        return;
    }
    if(fitAvg.count() < 5)
    {
        labelBgStatus->setText("Подгонка k: слишком мало данных, проверьте связь с прибором");
        return;
    }
    const double meas = fitAvg.average();
    const double ref = fitRefPA;
    if(meas == 0 || (meas > 0) != (ref > 0))
    {
        labelBgStatus->setText(QString());
        QMessageBox::warning(this, "Подгонка k", QString("Измеренный ток %1 не совпадает по знаку с эталоном или равен нулю.").arg(formatCurrent(meas)));
        return;
    }
    const double relSem = qAbs(fitAvg.sem() / meas) * 100.0;
    const double factor = ref / meas;
    const double kOld = calib->k(r) * 1e12, kNew = kOld * factor;
    labelBgStatus->setText(QString());
    if(QMessageBox::question(this, "Подгонка k",
                             QString("Диапазон «%1».\nИзмерено (за вычетом фона): %2\n(среднее за %3 с, %4 точек; СКО среднего %5 %)\nЭталон: %6\n\n"
                                     "k: %7 → %8 пА/отсч. (×%9)\nФон этого диапазона пересчитается так же.\n\nПрименить?")
                             .arg(RWELLCalibration::rangeName(r)).arg(formatCurrent(meas))
                             .arg(fitAvg.durationMs() / 1000).arg(fitAvg.count()).arg(relSem, 0, 'f', relSem < 0.1 ? 3 : 2)
                             .arg(formatCurrent(ref))
                             .arg(kOld, 0, 'g', 6).arg(kNew, 0, 'g', 6).arg(factor, 0, 'g', 5)) != QMessageBox::Yes)
    {
        return;
    }
    calib->scaleRange(r, factor);
    refreshTable();
    labelBgStatus->setText(QString("k (%1) подогнан по эталону %2: %3 пА/отсч.").arg(RWELLCalibration::rangeName(r)).arg(formatCurrent(ref)).arg(kNew, 0, 'g', 6));
    emit calibrationChanged();
}

void WidgetCurrentTab::showEvent(QShowEvent *e)
{
    if(spinFit && spinFit->isEnabled())
    {
        spinFit->setValue(QSettings().value("Fit/seconds", spinFit->value()).toInt());
    }
    QWidget::showEvent(e);
}

bool WidgetCurrentTab::isBackgroundRunning() const
{
    return bgRunning;
}

void WidgetCurrentTab::nextBgRange()
{
    bgRange = bgQueue.takeFirst();
    bgOnRange = false;
    bgSwitchClock.start();
    bgLastRequestMs = 0;
    labelBgStatus->setText(QString("Фон, %1: переключение диапазона...").arg(RWELLCalibration::rangeName(bgRange)));
    if(bgRange != currentRange)
    {
        emit requestRange(bgRange);
    }
}

void WidgetCurrentTab::finishBg(bool ok, const QString &message)
{
    const bool was = bgRunning;
    bgRunning = false;
    bgQueue.clear();
    bgAvg.stop();
    setButtonRunning(false);
    progress->hide();
    for(int r = 0; r < RWELLCalibration::kRanges; r++) checkBgRange[r]->setEnabled(true);
    if(!was)
    {
        return;
    }
    // вернуть диапазон, на котором были до замера
    if(bgOriginalRange >= 0 && bgOriginalRange != currentRange)
    {
        emit requestRange(bgOriginalRange);
    }
    emit backgroundBusy(false);
    // коротко - какие диапазоны измерены (значения - в таблице), подробности (СКО) - в подсказке
    QStringList names;
    for(const QString& r : bgResults) names << r.section(' ', 0, 0);
    QString text = names.isEmpty() ? QString() : "Фон измерен: " + names.join(", ") + " (значения в таблице)";
    if(!ok && !message.isEmpty())
    {
        text = message + (names.isEmpty() ? QString() : ". Измерен: " + names.join(", "));
    }
    labelBgStatus->setText(text);
    labelBgStatus->setToolTip(bgResults.join("\n"));
}
