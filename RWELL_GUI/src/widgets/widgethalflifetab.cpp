#include "widgethalflifetab.h"
#include <QRegularExpression>
#include "uistyle.h"
#include "qcustomplot.h"
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QSettings>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFontMetrics>
#include <QtMath>
#include <algorithm>

namespace {
const double kMin = 60.0, kHour = 3600.0, kDay = 86400.0, kYear = 365.25 * 86400.0;
const int kMinSegmentBins = 30;      // участок короче 30 с в подгонку не берётся
const double kSystematic = 0.005;    // 0,5 % - запас на дрейф нуля и нелинейность при сравнении с библиотекой
const int kTableRows = 6;

QColor rangeColor(int range)
{
    // код диапазона: High (узкий) = 0, Medium = 1, Low (широкий) = 2
    if(range == 2) return QColor(0, 102, 0);
    if(range == 1) return QColor(40, 100, 220);
    return QColor(220, 120, 20);
}
}

// Периоды полураспада - рекомендованные данные DDEP (LNHB, Table de radionucléides).
// Нуклиды - типовой набор радионуклидных калибраторов (ПЭТ, ОФЭКТ, терапия, контрольные источники).
const QVector<WidgetHalfLifeTab::LibEntry>& WidgetHalfLifeTab::library()
{
    static const QVector<LibEntry> lib = {
        { "O-15",   122.24 },
        { "Rb-82",  1.2575 * kMin },
        { "N-13",   9.965 * kMin },
        { "C-11",   20.364 * kMin },
        { "Ga-68",  67.83 * kMin },
        { "F-18",   109.728 * kMin },
        { "Sc-44",  4.042 * kHour },
        { "Tc-99m", 6.0067 * kHour },
        { "Pb-212", 10.627 * kHour },
        { "Cu-64",  12.7004 * kHour },
        { "I-123",  13.2234 * kHour },
        { "Re-188", 17.004 * kHour },
        { "Ho-166", 26.824 * kHour },
        { "Sm-153", 46.284 * kHour },
        { "Cu-67",  61.83 * kHour },
        { "Y-90",   64.05 * kHour },
        { "Mo-99",  65.924 * kHour },
        { "Zr-89",  78.41 * kHour },
        { "In-111", 2.8047 * kDay },
        { "Tl-201", 3.0421 * kDay },
        { "Ga-67",  3.2612 * kDay },
        { "Re-186", 3.7186 * kDay },
        { "I-124",  4.1760 * kDay },
        { "Xe-133", 5.2475 * kDay },
        { "Lu-177", 6.6443 * kDay },
        { "Tb-161", 6.89 * kDay },
        { "I-131",  8.0233 * kDay },
        { "Ac-225", 9.9203 * kDay },
        { "Ra-223", 11.43 * kDay },
        { "P-32",   14.284 * kDay },
        { "Sr-82",  25.35 * kDay },
        { "Cr-51",  27.704 * kDay },
        { "Sr-89",  50.57 * kDay },
        { "I-125",  59.388 * kDay },
        { "Ge-68",  270.95 * kDay },
        { "Co-57",  271.81 * kDay },
        { "Na-22",  2.6029 * kYear },
        { "Co-60",  5.2711 * kYear },
        { "Ba-133", 10.539 * kYear },
        { "Cs-137", 30.05 * kYear },
    };
    return lib;
}

namespace {
// "Tc-99m" -> "tc99m"; "99mTc" -> "tc99m"
QString normNuclide(const QString& name)
{
    QString n;
    for(const QChar c : name)
    {
        if(c.isLetterOrNumber()) n += c.toLower();
    }
    const QRegularExpressionMatch m = QRegularExpression("^(\\d+m?)([a-z]+)$").match(n);
    if(m.hasMatch())
    {
        n = m.captured(2) + m.captured(1);
    }
    return n;
}
}

double WidgetHalfLifeTab::halfLifeSeconds(const QString &name)
{
    const QString n = normNuclide(name);
    if(n.isEmpty()) return 0.0;
    for(const LibEntry& e : library())
    {
        if(normNuclide(QString::fromUtf8(e.name)) == n) return e.seconds;
    }
    return 0.0;
}

QString WidgetHalfLifeTab::formatDuration(double s, int digits)
{
    auto num = [digits](double v) { return QString::number(v, 'g', digits).replace('.', ','); };
    if(s < 120) return num(s) + " с";
    if(s < 2 * kHour) return num(s / kMin) + " мин";
    if(s < 2 * kDay) return num(s / kHour) + " ч";
    if(s < kYear) return num(s / kDay) + " сут";
    return num(s / kYear) + " лет";
}

WidgetHalfLifeTab::WidgetHalfLifeTab(RWELLCalibration *calibration, QWidget *parent)
    : QWidget(parent), calib(calibration)
{
    QFont font;
    font.setFamily("Inter");
    font.setPixelSize(15);
    setFont(font);

    QHBoxLayout* top = new QHBoxLayout(this);
    top->setContentsMargins(8, 6, 8, 6);
    top->setSpacing(12);

    // слева - управление и результат
    QVBoxLayout* left = new QVBoxLayout();
    left->setSpacing(6);
    QHBoxLayout* hStart = new QHBoxLayout();
    hStart->setSpacing(6);
    buttonStart = new QPushButton();
    buttonStart->setFocusPolicy(Qt::NoFocus);
    hStart->addWidget(buttonStart);
    hStart->addSpacing(6);
    QLabel* lt = new QLabel("стоп при точности");
    hStart->addWidget(lt);
    spinTarget = new QDoubleSpinBox();
    spinTarget->setRange(0.1, 20.0);
    spinTarget->setDecimals(1);
    spinTarget->setSingleStep(0.5);
    spinTarget->setValue(1.0);
    spinTarget->setSuffix(" %");
    spinTarget->setToolTip("Замер остановится сам, когда погрешность T½ станет не больше заданной");
    hStart->addWidget(spinTarget);
    hStart->addStretch(1);
    left->addLayout(hStart);
    checkAuto = new QCheckBox("Автовыбор диапазона во время замера");
    checkAuto->setToolTip("Включено: при выходе тока за пределы диапазона прибор сам переключится, участки разных диапазонов "
                          "обрабатываются отдельно (переход после переключения вырезается).\n"
                          "Выключено: весь замер на диапазоне, выбранном вручную.");
    checkAuto->setChecked(QSettings().value("HalfLife/autoRange", true).toBool());
    connect(checkAuto, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("HalfLife/autoRange", on); });
    left->addWidget(checkAuto);

    QLabel* head = new QLabel("Период полураспада");
    head->setFont(UiStyle::captionFont());
    head->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    left->addWidget(head);
    labelResult = new QLabel("—");
    labelResult->setFont(UiStyle::font(26, true));
    labelResult->setStyleSheet(UiStyle::label());
    labelResult->setTextInteractionFlags(Qt::TextSelectableByMouse);
    left->addWidget(labelResult);
    labelInfo = new QLabel("Поместите источник в камеру и нажмите «Начать». Фон должен быть измерен.");
    labelInfo->setWordWrap(true);
    labelInfo->setFont(UiStyle::font(13));
    labelInfo->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    left->addWidget(labelInfo);
    labelWarn = new QLabel();
    labelWarn->setWordWrap(true);
    labelWarn->setFont(UiStyle::font(13));
    labelWarn->setStyleSheet(UiStyle::label("rgb(200,110,20)"));
    left->addWidget(labelWarn);
    left->addStretch(1);
    QWidget* leftBox = new QWidget();
    leftBox->setLayout(left);
    leftBox->setFixedWidth(380);
    left->setContentsMargins(0, 0, 0, 0);
    top->addWidget(leftBox);

    // в центре - ток (лог. шкала) и прямые подгонки
    plot = new QCustomPlot();
    plot->setMinimumHeight(250);
    plot->setBackground(QBrush(QColor("#fafafa")));
    plot->yAxis->setScaleType(QCPAxis::stLogarithmic);
    QSharedPointer<QCPAxisTickerLog> logTicker(new QCPAxisTickerLog);
    plot->yAxis->setTicker(logTicker);
    plot->yAxis->setNumberFormat("gb");
    plot->yAxis->setLabel("Ток без фона, пА");
    plot->xAxis->setLabel("Время, мин");
    top->addWidget(plot, 1);

    // справа - кандидаты из библиотеки
    QVBoxLayout* right = new QVBoxLayout();
    right->setSpacing(6);
    table = new QTableWidget(kTableRows, 3);
    table->setHorizontalHeaderLabels({ "Нуклид", "T½", "Отклонение" });
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setFixedWidth(360);
    table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    {
        // высота - ровно под заголовок и все строки, без прокрутки
        const int rowH = QFontMetrics(font).height() + 10;
        table->verticalHeader()->setDefaultSectionSize(rowH);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->setFixedHeight(rowH * (kTableRows + 1) + 6);
    }
    table->setStyleSheet("QTableWidget { border: 1px solid rgb(190,190,190); border-radius: 5px; background: white; gridline-color: rgb(225,225,225); }"
                         "QHeaderView::section { background: rgb(238,238,238); border: none; border-bottom: 1px solid rgb(205,205,205); padding: 2px; }");
    right->addWidget(table, 1);
    buttonChoose = new QPushButton("Выбрать нуклид");
    buttonChoose->setFocusPolicy(Qt::NoFocus);
    buttonChoose->setToolTip("Сделать выбранный в таблице нуклид текущим на вкладке «Активность»");
    buttonChoose->setEnabled(false);
    right->addWidget(buttonChoose);
    QLabel* src = new QLabel("T½ — рекомендованные данные DDEP (LNHB)");
    src->setFont(UiStyle::captionFont());
    src->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    right->addWidget(src);
    top->addLayout(right);

    connect(buttonStart, SIGNAL(clicked()), this, SLOT(onStartClicked()));
    connect(buttonChoose, SIGNAL(clicked()), this, SLOT(onChooseClicked()));
    connect(table, &QTableWidget::itemSelectionChanged, this, [this]() {
        buttonChoose->setEnabled(!table->selectedItems().isEmpty() && !table->item(table->currentRow(), 0)->text().isEmpty());
    });
    setRunning(false);
}

bool WidgetHalfLifeTab::autoRangeEnabled() const
{
    return checkAuto && checkAuto->isChecked();
}

void WidgetHalfLifeTab::setRunning(bool r)
{
    running = r;
    buttonStart->setText(r ? "Стоп" : "Начать");
    buttonStart->setStyleSheet(r ? QString("QPushButton { border: 1px solid rgb(200,110,20); border-radius: 6px; "
                                           "background-color: rgb(230,140,40); color: white; padding: 0px 12px; min-height: 26px; }")
                                 : UiStyle::primaryButton());
}

void WidgetHalfLifeTab::onStartClicked()
{
    if(running)
    {
        stopAll("Остановлено");
        return;
    }
    segments.clear();
    curRange = -1;
    binN = 0;
    binSum = 0;
    skippedOverload = 0;
    skippedNonPositive = 0;
    lastViewMs = 0;
    clock.start();
    labelResult->setText("—");
    labelWarn->clear();
    labelInfo->setText("Идёт накопление...");
    table->clearContents();
    plot->clearGraphs();
    plot->clearItems();
    plot->replot();
    setRunning(true);
}

void WidgetHalfLifeTab::stopAll(const QString &reason)
{
    if(!running)
    {
        return;
    }
    finishBin();
    setRunning(false);
    updateView();
    if(!reason.isEmpty())
    {
        labelInfo->setText(reason + ". " + labelInfo->text());
    }
}

void WidgetHalfLifeTab::connectionLost()
{
    if(!running)
    {
        return;
    }
    finishBin();
    curRange = -1;   // после восстановления - новый участок со своим свободным членом, после успокоения сигнала
    labelInfo->setText("Связь с прибором потеряна, замер продолжится после восстановления. " + labelInfo->text());
}

void WidgetHalfLifeTab::onFrame(int range, double rawCurrentPA, bool overload)
{
    if(!running)
    {
        return;
    }
    const double t = clock.elapsed() / 1000.0;
    // смена диапазона: текущая секунда не дописывается, новый участок - после успокоения сигнала
    if(range != curRange)
    {
        binN = 0;
        binSum = 0;
        curRange = range;
        settling = true;
        settle.start();
    }
    if(settling)
    {
        if(!settle.add(rawCurrentPA))
        {
            return;
        }
        settling = false;
        segments.push_back(Segment{ range, {} });
        binStart = t;
    }
    if(overload)
    {
        skippedOverload++;
        binN = 0;
        binSum = 0;
        binStart = t;
        return;
    }
    const double net = rawCurrentPA - (calib->backgroundMeasured(range) ? calib->backgroundPA(range) : 0.0);
    binSum += net;
    binN++;
    if(t - binStart >= 1.0)
    {
        finishBin();
        binStart = t;
    }
    if(clock.elapsed() - lastViewMs >= 1000)
    {
        lastViewMs = clock.elapsed();
        updateView();
    }
}

void WidgetHalfLifeTab::finishBin()
{
    if(binN < 5 || segments.isEmpty())
    {
        binN = 0;
        binSum = 0;
        return;
    }
    const double mean = binSum / binN;
    const double tMid = binStart + 0.5;
    if(mean > 0)
    {
        segments.last().bins.push_back(Bin{ tMid, mean });
    }
    else
    {
        skippedNonPositive++;
    }
    binN = 0;
    binSum = 0;
}

WidgetHalfLifeTab::Fit WidgetHalfLifeTab::fit() const
{
    // ln I = a_k - λ t (+ c t²): общий наклон, свой уровень для каждого участка.
    // Два прохода: без весов, затем с весом участка 1/дисперсия остатков (на узком и широком диапазоне шум разный)
    Fit f;
    for(int k = 0; k < segments.size(); k++)
    {
        if(segments[k].bins.size() >= kMinSegmentBins) f.used << k;
    }
    if(f.used.isEmpty())
    {
        return f;
    }
    const double ts = 1000.0; // время в тысячах секунд - числа одного порядка
    QVector<double> w(f.used.size(), 1.0);
    double lambda = 0, sxx = 0, s2 = 1;
    for(int pass = 0; pass < 2; pass++)
    {
        double sxy = 0;
        sxx = 0;
        QVector<double> mt(f.used.size()), my(f.used.size());
        for(int u = 0; u < f.used.size(); u++)
        {
            const QVector<Bin>& b = segments[f.used[u]].bins;
            double st = 0, sy = 0;
            for(const Bin& x : b) { st += x.t / ts; sy += qLn(x.i); }
            mt[u] = st / b.size();
            my[u] = sy / b.size();
            for(const Bin& x : b)
            {
                const double dx = x.t / ts - mt[u], dy = qLn(x.i) - my[u];
                sxx += w[u] * dx * dx;
                sxy += w[u] * dx * dy;
            }
        }
        if(sxx <= 0)
        {
            return f;
        }
        lambda = -sxy / sxx;
        // остатки по участкам
        double chi = 0;
        int n = 0;
        f.level.resize(f.used.size());
        for(int u = 0; u < f.used.size(); u++)
        {
            const QVector<Bin>& b = segments[f.used[u]].bins;
            f.level[u] = my[u] + lambda * mt[u];
            double r2 = 0;
            for(const Bin& x : b)
            {
                const double r = qLn(x.i) - (f.level[u] - lambda * x.t / ts);
                r2 += r * r;
            }
            chi += w[u] * r2;
            n += b.size();
            if(pass == 0) w[u] = 1.0 / qMax(1e-12, r2 / qMax(1, b.size() - 2));
        }
        f.points = n;
        s2 = chi / qMax(1, n - f.used.size() - 1);
    }
    f.lambda = lambda / ts;
    f.sigma = qSqrt(s2 / sxx) / ts;

    // проверка на одну экспоненту: квадратичный член c при t² (по тем же весам)
    {
        double a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
        for(int u = 0; u < f.used.size(); u++)
        {
            const QVector<Bin>& b = segments[f.used[u]].bins;
            double st = 0, st2 = 0, sy = 0;
            for(const Bin& x : b) { const double tt = x.t / ts; st += tt; st2 += tt * tt; sy += qLn(x.i); }
            const double mt = st / b.size(), mt2 = st2 / b.size(), my = sy / b.size();
            for(const Bin& x : b)
            {
                const double tt = x.t / ts, x1 = tt - mt, x2 = tt * tt - mt2, dy = qLn(x.i) - my;
                a11 += w[u] * x1 * x1; a12 += w[u] * x1 * x2; a22 += w[u] * x2 * x2;
                b1 += w[u] * x1 * dy; b2 += w[u] * x2 * dy;
            }
        }
        const double det = a11 * a22 - a12 * a12;
        if(det > 0)
        {
            f.curv = (a11 * b2 - a12 * b1) / det;
            f.curvSigma = qSqrt(s2 * a11 / det);
        }
    }
    f.ok = true;
    return f;
}

void WidgetHalfLifeTab::updateView()
{
    const Fit f = fit();
    const double elapsed = clock.isValid() ? clock.elapsed() / 1000.0 : 0;
    int bins = 0;
    for(const Segment& s : segments) bins += s.bins.size();
    QStringList ranges;
    for(const Segment& s : segments) ranges << RWELLCalibration::rangeName(s.range);
    labelInfo->setText(QString("Время: %1, точек (по 1 с): %2, участков: %3%4")
                       .arg(formatDuration(elapsed, 3)).arg(bins).arg(segments.size())
                       .arg(ranges.isEmpty() ? QString() : " (" + ranges.join(", ") + ")"));
    QStringList warn;
    if(curRange >= 0 && !calib->backgroundMeasured(curRange))
        warn << "Фон этого диапазона не измерен — для слабого источника результат будет искажён.";
    if(skippedOverload > 0)
        warn << QString("Перегрузка АЦП: %1 кадров не учтено — переключите на более широкий диапазон.").arg(skippedOverload);
    if(skippedNonPositive > 0)
        warn << QString("Ток без фона не положителен в %1 с — источник слишком слабый или фон измерен неверно.").arg(skippedNonPositive);

    if(!f.ok)
    {
        labelResult->setText("—");
        if(running) warn << QString("Нужно не менее %1 с на одном диапазоне.").arg(kMinSegmentBins);
        labelWarn->setText(warn.join("\n"));
        updatePlot(f);
        return;
    }
    const bool significant = f.lambda > 2 * f.sigma;
    if(significant)
    {
        const double T = qLn(2.0) / f.lambda;
        const double rel = f.sigma / f.lambda;
        labelResult->setText(QString("%1 ± %2 %").arg(formatDuration(T, 4)).arg(QString::number(rel * 100, 'f', rel < 0.1 ? 2 : 1).replace('.', ',')));
        // отклонение от одной экспоненты значимо - смесь или дочерний нуклид
        if(f.curvSigma > 0 && qAbs(f.curv) > 4 * f.curvSigma)
            warn << "Спад не описывается одной экспонентой: возможна смесь нуклидов или накопление дочернего.";
        if(running && elapsed >= 60 && rel * 100 <= spinTarget->value())
        {
            setRunning(false);
            labelInfo->setText("Достигнута заданная точность. " + labelInfo->text());
        }
    }
    else if(f.lambda + 2 * f.sigma > 0)
    {
        labelResult->setText("больше " + formatDuration(qLn(2.0) / (f.lambda + 2 * f.sigma), 2));
        warn << "Спад пока не заметен на фоне шума: долгоживущий нуклид или мало времени. Показана нижняя граница (95 %).";
    }
    else
    {
        labelResult->setText("—");
        warn << "Ток растёт, а не спадает: проверьте источник и фон.";
    }
    labelWarn->setText(warn.join("\n"));
    updatePlot(f);
    updateCandidates(f);
}

void WidgetHalfLifeTab::updatePlot(const Fit& f)
{
    plot->clearGraphs();
    double tMax = 1;
    for(int k = 0; k < segments.size(); k++)
    {
        const Segment& s = segments[k];
        QCPGraph* g = plot->addGraph();
        const bool used = f.used.contains(k);
        QColor c = rangeColor(s.range);
        if(!used) c = QColor(170, 170, 170);
        g->setLineStyle(QCPGraph::lsNone);
        g->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssDisc, c, c, 3));
        QVector<double> x, y;
        for(const Bin& b : s.bins) { x << b.t / 60.0; y << b.i; tMax = qMax(tMax, b.t / 60.0); }
        g->setData(x, y, true);
    }
    if(f.ok)
    {
        for(int u = 0; u < f.used.size(); u++)
        {
            const QVector<Bin>& b = segments[f.used[u]].bins;
            QCPGraph* g = plot->addGraph();
            g->setPen(QPen(QColor(30, 30, 30), 1.5));
            const double t0 = b.first().t, t1 = b.last().t;
            const double lam = f.lambda * 1000.0;
            g->setData(QVector<double>{ t0 / 60.0, t1 / 60.0 },
                       QVector<double>{ qExp(f.level[u] - lam * t0 / 1000.0), qExp(f.level[u] - lam * t1 / 1000.0) }, true);
        }
    }
    plot->rescaleAxes();
    // по вертикали - с запасом, иначе при малом спаде линия прижата к краям
    const QCPRange yr = plot->yAxis->range();
    if(yr.lower > 0)
    {
        const double mid = qSqrt(yr.lower * yr.upper);
        const double half = qMax(qSqrt(yr.upper / yr.lower), 1.02);
        plot->yAxis->setRange(mid / half / 1.02, mid * half * 1.02);
    }
    plot->xAxis->setRange(0, tMax * 1.02);
    plot->replot();
}

void WidgetHalfLifeTab::updateCandidates(const Fit& f)
{
    struct Cand { QString name; double T; double dev; double z; bool match; };
    QVector<Cand> c;
    const bool significant = f.lambda > 2 * f.sigma;
    const double T = significant ? qLn(2.0) / f.lambda : 0.0;
    const double lowLimit = (!significant && f.lambda + 2 * f.sigma > 0) ? qLn(2.0) / (f.lambda + 2 * f.sigma) : 0.0;
    for(const LibEntry& e : library())
    {
        Cand x{ e.name, e.seconds, 0, 0, false };
        if(significant)
        {
            const double sigT = T * qSqrt(qPow(f.sigma / f.lambda, 2) + kSystematic * kSystematic);
            x.dev = (T - e.seconds) / e.seconds;
            x.z = (T - e.seconds) / sigT;
            x.match = qAbs(x.z) <= 2.0;
        }
        else
        {
            x.match = lowLimit > 0 && e.seconds >= lowLimit;
            x.dev = 0;
        }
        c << x;
    }
    if(significant)
    {
        std::sort(c.begin(), c.end(), [](const Cand& a, const Cand& b) { return qAbs(a.z) < qAbs(b.z); });
    }
    else
    {
        // долгоживущий: подходят все с T½ выше границы, ближайшие к ней - сверху
        c.erase(std::remove_if(c.begin(), c.end(), [](const Cand& a) { return !a.match; }), c.end());
    }
    const QString prev = table->currentRow() >= 0 && table->item(table->currentRow(), 0) ? table->item(table->currentRow(), 0)->text() : QString();
    table->blockSignals(true);
    table->clearContents();
    for(int r = 0; r < kTableRows && r < c.size(); r++)
    {
        auto item = [&](const QString& s) {
            QTableWidgetItem* it = new QTableWidgetItem(s);
            if(c[r].match) it->setBackground(QColor(215, 240, 215));
            else it->setForeground(QColor(150, 150, 150));
            return it;
        };
        table->setItem(r, 0, item(c[r].name));
        table->setItem(r, 1, item(formatDuration(c[r].T, 4)));
        table->setItem(r, 2, item(significant ? QString("%1%2 %").arg(c[r].dev >= 0 ? "+" : "−")
                                                 .arg(QString::number(qAbs(c[r].dev) * 100, 'f', qAbs(c[r].dev) < 0.1 ? 1 : 0).replace('.', ','))
                                              : QString("подходит")));
        if(c[r].name == prev) table->selectRow(r);
    }
    // совпавший лучший кандидат выделяется сам - сразу можно нажать «Выбрать нуклид»
    if(table->currentRow() < 0 && significant && !c.isEmpty() && c[0].match)
    {
        table->selectRow(0);
    }
    table->blockSignals(false);
    buttonChoose->setEnabled(table->currentRow() >= 0 && table->item(table->currentRow(), 0));
}

void WidgetHalfLifeTab::onChooseClicked()
{
    const int r = table->currentRow();
    if(r >= 0 && table->item(r, 0))
    {
        emit nuclideChosen(table->item(r, 0)->text());
    }
}
