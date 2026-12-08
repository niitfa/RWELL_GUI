#include "widgetsessionstab.h"
#include "uistyle.h"
#include "qcustomplot.h"
#include <QListWidget>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QTextStream>
#include <QStandardPaths>
#include <QFileDialog>
#include <QThread>
#include <QTimer>
#include <QElapsedTimer>
#include <QSharedPointer>
#include <QShowEvent>
#include <QtMath>
#include <algorithm>

namespace {
// величины для графика: подпись, столбец журнала, единицы
struct Quantity { const char* title; const char* column; const char* unit; };
const Quantity kQuantities[] = {
    { "Активность без фона", "Activity no BG (MBq)",     "МБк" },
    { "Активность",          "Activity (MBq)",           "МБк" },
    { "Ток",                 "Current (pA)",             "пА" },
    { "Код АЦП",             "Activity (count)",         "отсч." },
    { "Напряжение",          "Voltage (V)",              "В" },
    { "Давление",            "Pressure (at)",            "атм" },
    { "Температура",         "Temperature (celc)",       "°C" },
    { "P/T от заправки",     "P/T dev from filling (%)", "%" },
};
const int kMaxPlotPoints = 20000; // больше - прореживание для показа (мин./макс. в интервале)

QString durationText(qint64 sec)
{
    if(sec < 0) sec = 0;
    const qint64 h = sec / 3600, m = (sec % 3600) / 60, s = sec % 60;
    if(h > 0) return QString("%1 ч %2 мин").arg(h).arg(m);
    if(m > 0) return QString("%1 мин %2 с").arg(m).arg(s);
    return QString("%1 с").arg(s);
}

QDateTime parseStamp(const QString& date, const QString& time)
{
    QDateTime dt = QDateTime::fromString(date + " " + time, "dd.MM.yyyy HH:mm:ss.zzz");
    if(!dt.isValid())
    {
        dt = QDateTime::fromString(date + " " + time, "dd.MM.yyyy HH:mm:ss");
    }
    return dt;
}

QString rangeTitle(const QString& r)
{
    const QString l = r.trimmed().toLower();
    if(l == "wide" || l == "low") return "Широкий";
    if(l == "medium") return "Средний";
    if(l == "narrow" || l == "high") return "Узкий";
    return r.trimmed();
}
}

QString WidgetSessionsTab::sessionsRoot()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if(path.isEmpty())
    {
        path = QDir::homePath();
    }
    return path + "/RWELL_SESSIONS";
}

WidgetSessionsTab::WidgetSessionsTab(QWidget *parent) : QWidget(parent)
{
    QFont font;
    font.setFamily("Inter");
    font.setPixelSize(15);
    setFont(font);

    QHBoxLayout* top = new QHBoxLayout(this);
    top->setContentsMargins(8, 6, 8, 6);
    top->setSpacing(12);

    // слева - список сессий
    QVBoxLayout* left = new QVBoxLayout();
    left->setSpacing(6);
    QHBoxLayout* hButtons = new QHBoxLayout();
    hButtons->setSpacing(6);
    buttonRefresh = new QPushButton("Обновить");
    buttonOpen = new QPushButton("Открыть файл…");
    buttonRefresh->setFocusPolicy(Qt::NoFocus);
    buttonOpen->setFocusPolicy(Qt::NoFocus);
    buttonOpen->setToolTip("Открыть журнал из другой папки");
    hButtons->addWidget(buttonRefresh);
    hButtons->addWidget(buttonOpen);
    hButtons->addStretch(1);
    left->addLayout(hButtons);
    list = new QListWidget();
    list->setFixedWidth(330);
    list->setMinimumHeight(220);
    list->setStyleSheet("QListWidget { border: 1px solid rgb(190,190,190); border-radius: 5px; background: white; }"
                        "QListWidget::item { padding: 3px 4px; }"
                        "QListWidget::item:selected { background: rgb(60,120,230); color: white; }");
    list->setToolTip(QDir::toNativeSeparators(sessionsRoot()));
    left->addWidget(list, 1);
    labelStatus = new QLabel();
    labelStatus->setFont(UiStyle::captionFont());
    labelStatus->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    labelStatus->setWordWrap(true);
    labelStatus->setFixedWidth(330);
    left->addWidget(labelStatus);
    top->addLayout(left);

    // справа - график и сводка
    QVBoxLayout* right = new QVBoxLayout();
    right->setSpacing(6);
    QHBoxLayout* hPlot = new QHBoxLayout();
    hPlot->setSpacing(6);
    hPlot->addWidget(new QLabel("Величина:"));
    comboQuantity = new QComboBox();
    comboQuantity->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    comboQuantity->setMinimumWidth(QFontMetrics(font).horizontalAdvance("Активность без фона") + 50);
    hPlot->addWidget(comboQuantity);
    buttonFitAll = new QPushButton("Весь график");
    buttonFitAll->setFocusPolicy(Qt::NoFocus);
    hPlot->addWidget(buttonFitAll);
    QLabel* hint = new QLabel("колесо - масштаб, мышь - сдвиг; пунктир - смена диапазона");
    hint->setFont(UiStyle::captionFont());
    hint->setStyleSheet(UiStyle::label(UiStyle::textMuted()));
    hPlot->addSpacing(8);
    hPlot->addWidget(hint);
    hPlot->addStretch(1);
    right->addLayout(hPlot);

    plotWidget = new QCustomPlot();
    plotWidget->setMinimumHeight(240);
    plotWidget->setBackground(QBrush(QColor("#fafafa")));
    plotWidget->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    QSharedPointer<QCPAxisTickerTime> ticker(new QCPAxisTickerTime);
    ticker->setTimeFormat("%h:%m:%s");
    plotWidget->xAxis->setTicker(ticker);
    plotWidget->xAxis->setLabel("Время от начала записи, ч:мин:с");
    plotWidget->addGraph();
    plotWidget->graph(0)->setPen(QPen(QColor(0, 102, 0), 1.2));
    right->addWidget(plotWidget, 1);

    labelSummary = new QLabel("Выберите сессию в списке");
    labelSummary->setWordWrap(true);
    labelSummary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelSummary->setFont(UiStyle::font(13));
    // высота сводки постоянная (6 строк): высота вкладки не зависит от выбранной сессии
    labelSummary->setFixedHeight(QFontMetrics(UiStyle::font(13)).lineSpacing() * 6 + 4);
    labelSummary->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    labelSummary->setStyleSheet(UiStyle::label());
    right->addWidget(labelSummary);
    top->addLayout(right, 1);

    connect(buttonRefresh, SIGNAL(clicked()), this, SLOT(refreshList()));
    connect(buttonOpen, SIGNAL(clicked()), this, SLOT(onOpenFile()));
    connect(list, SIGNAL(itemSelectionChanged()), this, SLOT(onSessionSelected()));
    connect(comboQuantity, SIGNAL(currentIndexChanged(int)), this, SLOT(onQuantityChanged()));
    connect(buttonFitAll, SIGNAL(clicked()), this, SLOT(onFitAll()));
    // открытый журнал проверяется раз в 3 с: если в него идёт запись, график дорисовывается
    growthClock = new QElapsedTimer();
    watchTimer = new QTimer(this);
    connect(watchTimer, SIGNAL(timeout()), this, SLOT(checkGrowth()));
    watchTimer->start(3000);
}

void WidgetSessionsTab::showEvent(QShowEvent *e)
{
    // список читается при первом открытии вкладки, а не при запуске программы
    if(!listedOnce)
    {
        listedOnce = true;
        refreshList();
    }
    QWidget::showEvent(e);
}

QString WidgetSessionsTab::quickInfo(const QString &path)
{
    // быстро: шапка и первая строка данных с начала файла, последняя строка - с конца
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly))
    {
        return QString();
    }
    QStringList cols;
    QString first;
    for(int i = 0; i < 60 && !f.atEnd(); i++)
    {
        QString line = QString::fromUtf8(f.readLine()).trimmed();
        if(line.startsWith(QChar(0xFEFF))) line.remove(0, 1);
        if(line.startsWith("Time,Date,"))
        {
            cols = line.split(',');
            first = QString::fromUtf8(f.readLine()).trimmed();
            break;
        }
    }
    if(cols.isEmpty() || first.isEmpty())
    {
        return "нет данных";
    }
    const qint64 size = f.size();
    f.seek(qMax<qint64>(0, size - 4096));
    QStringList tail = QString::fromUtf8(f.readAll()).split('\n', QString::SkipEmptyParts);
    QString last = tail.isEmpty() ? first : tail.last().trimmed();
    const QStringList a = first.split(','), b = last.split(',');
    QString info;
    if(a.size() > 1 && b.size() > 1)
    {
        const QDateTime t0 = parseStamp(a[1], a[0]), t1 = parseStamp(b[1], b[0]);
        if(t0.isValid() && t1.isValid())
        {
            info = durationText(t0.secsTo(t1));
        }
    }
    const int iNuc = cols.indexOf("Nuclide");
    if(iNuc >= 0 && b.size() > iNuc && !b[iNuc].isEmpty())
    {
        info += (info.isEmpty() ? "" : ", ") + b[iNuc];
    }
    return info;
}

void WidgetSessionsTab::refreshList()
{
    const QString current = list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString();
    list->blockSignals(true);
    list->clear();
    QDir root(sessionsRoot());
    struct Entry { QDateTime when; QString path; QString title; };
    QVector<Entry> entries;
    if(root.exists())
    {
        // в каждой папке сессии (дата-время) - журналы; старые без расширения тоже читаются
        for(const QFileInfo& d : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            for(const QFileInfo& fi : QDir(d.absoluteFilePath()).entryInfoList(QDir::Files))
            {
                const QString suf = fi.suffix().toLower();
                if(!suf.isEmpty() && suf != "csv" && suf != "txt")
                {
                    continue;
                }
                QDateTime when = QDateTime::fromString(d.fileName(), "yyyy-MM-dd-HH-mm-ss");
                if(!when.isValid()) when = fi.lastModified();
                entries.push_back({ when, fi.absoluteFilePath(), fi.fileName() });
            }
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& x, const Entry& y) { return x.when > y.when; });
    for(const Entry& e : entries)
    {
        const QString info = quickInfo(e.path);
        QListWidgetItem* it = new QListWidgetItem(e.when.toString("dd.MM.yyyy HH:mm") + "   " + e.title +
                                                  (info.isEmpty() ? QString() : "\n" + info));
        it->setData(Qt::UserRole, e.path);
        it->setToolTip(QDir::toNativeSeparators(e.path));
        list->addItem(it);
        if(e.path == current)
        {
            list->setCurrentItem(it);
        }
    }
    list->blockSignals(false);
    labelStatus->setText(entries.isEmpty()
                         ? "Сессий нет: " + QDir::toNativeSeparators(sessionsRoot())
                         : QString("Сессий: %1. Папка: %2").arg(entries.size()).arg(QDir::toNativeSeparators(sessionsRoot())));
}

void WidgetSessionsTab::onOpenFile()
{
    const QString path = QFileDialog::getOpenFileName(this, "Открыть журнал RWELL", sessionsRoot(),
                                                      "Журналы (*.csv *.txt);;Все файлы (*)");
    if(!path.isEmpty())
    {
        list->clearSelection();
        load(path);
    }
}

void WidgetSessionsTab::onSessionSelected()
{
    QListWidgetItem* it = list->currentItem();
    if(it && it->isSelected())
    {
        load(it->data(Qt::UserRole).toString());
    }
}

WidgetSessionsTab::Data WidgetSessionsTab::parse(const QString &path)
{
    Data d;
    d.path = path;
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly))
    {
        d.error = "не удалось открыть файл";
        return d;
    }
    QTextStream in(&f);
    in.setCodec("UTF-8");
    QStringList cols;
    // шапка: "ключ,значение" до строки с именами столбцов
    while(!in.atEnd())
    {
        QString line = in.readLine().trimmed();
        if(line.startsWith(QChar(0xFEFF))) line.remove(0, 1);
        if(line.startsWith("Time,Date,"))
        {
            cols = line.split(',');
            break;
        }
        const int c = line.indexOf(',');
        if(c > 0)
        {
            d.header[line.left(c)] = line.mid(c + 1);
        }
    }
    if(cols.isEmpty())
    {
        d.error = "не найдена строка с именами столбцов - это не журнал RWELL";
        return d;
    }
    for(int i = 0; i < cols.size(); i++) cols[i] = cols[i].trimmed();
    QVector<int> idx;
    for(const Quantity& q : kQuantities)
    {
        const int i = cols.indexOf(q.column);
        idx.push_back(i);
        if(i >= 0) d.columns << q.column;
    }
    const int iRange = qMax(cols.indexOf("Range"), cols.indexOf("Sensitivity"));
    const int iNuc = cols.indexOf("Nuclide");
    const int iS = cols.indexOf("S (pA/MBq)");
    const int iBg = cols.indexOf("Background (pA)");
    const int iHv = cols.indexOf("Voltage (V)");
    const int iOv = cols.indexOf("ADC overload");
    const int iLink = cols.indexOf("Link");
    d.hasOverload = iOv >= 0;
    const int nq = static_cast<int>(sizeof(kQuantities) / sizeof(kQuantities[0]));
    QVector<QVector<double> > vals(nq);
    while(!in.atEnd())
    {
        const QString line = in.readLine();
        if(line.isEmpty()) continue;
        const QStringList p = line.split(',');
        if(p.size() < 3) continue;
        const QDateTime ts = parseStamp(p[1], p[0]);
        if(!ts.isValid()) continue; // недописанная последняя строка и т.п.
        if(!d.start.isValid()) d.start = ts;
        d.end = ts;
        d.t.push_back(d.start.msecsTo(ts) / 1000.0);
        for(int q = 0; q < nq; q++)
        {
            if(idx[q] >= 0)
            {
                bool ok = false;
                const double v = idx[q] < p.size() ? p[idx[q]].toDouble(&ok) : 0.0;
                vals[q].push_back(ok ? v : qQNaN());
            }
        }
        d.range << (iRange >= 0 && iRange < p.size() ? p[iRange] : QString());
        d.nuclide << (iNuc >= 0 && iNuc < p.size() ? p[iNuc] : QString());
        d.s.push_back(iS >= 0 && iS < p.size() ? p[iS].toDouble() : qQNaN());
        d.bg.push_back(iBg >= 0 && iBg < p.size() ? p[iBg].toDouble() : qQNaN());
        d.hv.push_back(iHv >= 0 && iHv < p.size() ? p[iHv].toDouble() : qQNaN());
        if(iOv >= 0 && iOv < p.size() && p[iOv].trimmed() == "1") d.overloadRows++;
        if(iLink >= 0 && iLink < p.size())
        {
            const QString link = p[iLink].trimmed();
            if(link.startsWith("settling")) d.settlingRows++;
            const int r = link.indexOf("restored after ");
            if(r >= 0)
            {
                d.reconnects++;
                d.reconnectGapSec += link.mid(r + 15).section(' ', 0, 0).toDouble();
            }
        }
    }
    for(int q = 0; q < nq; q++)
    {
        if(idx[q] >= 0) d.values[kQuantities[q].column] = vals[q];
    }
    if(d.t.isEmpty())
    {
        d.error = "в журнале нет строк с данными";
    }
    return d;
}

void WidgetSessionsTab::load(const QString &path)
{
    // большие журналы читаются в отдельном потоке - окно не замирает
    const int serial = ++loadSerial;
    if(!reloading || path != data.path)
    {
        reloading = false;
        labelSummary->setText("Чтение: " + QDir::toNativeSeparators(path) + " ...");
    }
    loading = true;
    loadedSize = QFileInfo(path).size();
    QSharedPointer<Data> result(new Data);
    QThread* th = QThread::create([path, result]() { *result = parse(path); });
    connect(th, &QThread::finished, this, [this, th, result, serial]() {
        th->deleteLater();
        loading = false;
        if(serial != loadSerial)
        {
            return; // пока читали, выбрали другую сессию
        }
        data = *result;
        // в списке величин - только те, что есть в журнале; выбор сохраняется
        const QString prev = comboQuantity->currentData().toString();
        comboQuantity->blockSignals(true);
        comboQuantity->clear();
        for(const Quantity& q : kQuantities)
        {
            if(data.columns.contains(q.column))
            {
                comboQuantity->addItem(q.title, QString(q.column));
            }
        }
        const int i = comboQuantity->findData(prev);
        comboQuantity->setCurrentIndex(i >= 0 ? i : 0);
        comboQuantity->blockSignals(false);
        // перечитывание растущего файла: если график показан целиком - показываем целиком новый,
        // если пользователь приблизил участок - оставляем его масштаб
        const bool keepView = reloading && !(qAbs(plotWidget->xAxis->range().lower - fittedXLower) < 1e-6
                                              && qAbs(plotWidget->xAxis->range().upper - fittedXUpper) < 1e-6);
        const QCPRange xr = plotWidget->xAxis->range(), yr = plotWidget->yAxis->range();
        plot();
        if(keepView)
        {
            plotWidget->xAxis->setRange(xr);
            plotWidget->yAxis->setRange(yr);
            plotWidget->replot();
        }
        reloading = false;
        showSummary();
    });
    th->start();
}

void WidgetSessionsTab::onQuantityChanged()
{
    plot();
}

void WidgetSessionsTab::checkGrowth()
{
    if(loading || data.path.isEmpty() || !isVisible())
    {
        return;
    }
    const qint64 size = QFileInfo(data.path).size();
    if(size > loadedSize && loadedSize >= 0)
    {
        growthClock->start();
        reloading = true;
        load(data.path);
    }
}

void WidgetSessionsTab::onFitAll()
{
    plotWidget->rescaleAxes();
    plotWidget->yAxis->scaleRange(1.1, plotWidget->yAxis->range().center());
    plotWidget->replot();
    fittedXLower = plotWidget->xAxis->range().lower;
    fittedXUpper = plotWidget->xAxis->range().upper;
}

void WidgetSessionsTab::plot()
{
    plotWidget->clearItems();
    QCPGraph* g = plotWidget->graph(0);
    g->data()->clear();
    const QString col = comboQuantity->currentData().toString();
    if(!data.error.isEmpty() || col.isEmpty() || !data.values.contains(col))
    {
        plotWidget->replot();
        return;
    }
    const QVector<double>& v = data.values[col];
    QString unit;
    QString title;
    for(const Quantity& q : kQuantities)
    {
        if(col == q.column) { unit = q.unit; title = q.title; }
    }
    // крупные значения - в более крупных единицах (как в окне: от 1000 МБк - ГБк, от 1000 пА - нА)
    double maxAbs = 0;
    for(double x : v) if(!qIsNaN(x)) maxAbs = qMax(maxAbs, qAbs(x));
    double scale = 1.0;
    if(unit == "МБк" && maxAbs >= 1000.0) { unit = "ГБк"; scale = 1e-3; }
    if(unit == "пА" && maxAbs >= 1e6) { unit = "мкА"; scale = 1e-6; }
    else if(unit == "пА" && maxAbs >= 1000.0) { unit = "нА"; scale = 1e-3; }
    plotWidget->yAxis->setLabel(unit); // название величины - в списке над графиком

    // прореживание для показа: в каждом интервале - минимум и максимум (выбросы не теряются)
    QVector<double> xs, ys;
    const int n = v.size();
    if(n <= kMaxPlotPoints)
    {
        for(int i = 0; i < n; i++) { xs << data.t[i]; ys << v[i] * scale; }
    }
    else
    {
        const int buckets = kMaxPlotPoints / 2;
        for(int b = 0; b < buckets; b++)
        {
            const int i0 = static_cast<int>(static_cast<qint64>(n) * b / buckets);
            const int i1 = static_cast<int>(static_cast<qint64>(n) * (b + 1) / buckets);
            int iMin = -1, iMax = -1;
            for(int i = i0; i < i1; i++)
            {
                if(qIsNaN(v[i])) continue;
                if(iMin < 0 || v[i] < v[iMin]) iMin = i;
                if(iMax < 0 || v[i] > v[iMax]) iMax = i;
            }
            if(iMin < 0) continue;
            const int a = qMin(iMin, iMax), c = qMax(iMin, iMax);
            xs << data.t[a]; ys << v[a] * scale;
            if(c != a) { xs << data.t[c]; ys << v[c] * scale; }
        }
    }
    g->setData(xs, ys, true);

    // смены диапазона - вертикальный пунктир (не более 300 линий, иначе график тормозит)
    int marks = 0;
    for(int i = 1; i < data.range.size() && marks < 300; i++)
    {
        if(data.range[i] != data.range[i - 1])
        {
            QCPItemStraightLine* line = new QCPItemStraightLine(plotWidget);
            line->point1->setCoords(data.t[i], 0);
            line->point2->setCoords(data.t[i], 1);
            line->setPen(QPen(QColor(150, 150, 150), 1, Qt::DashLine));
            marks++;
        }
    }
    onFitAll();
}

void WidgetSessionsTab::showSummary()
{
    if(!data.error.isEmpty())
    {
        labelSummary->setText(QDir::toNativeSeparators(data.path) + "\nОшибка: " + data.error);
        return;
    }
    QStringList lines;
    lines << QString("%1 – %2, длительность %3, строк: %4")
             .arg(data.start.toString("dd.MM.yyyy HH:mm:ss"))
             .arg(data.end.toString(data.start.date() == data.end.date() ? "HH:mm:ss" : "dd.MM.yyyy HH:mm:ss"))
             .arg(durationText(data.start.secsTo(data.end)))
             .arg(data.t.size());
    // нуклиды и S - без повторов, в порядке появления
    QStringList nucs;
    for(int i = 0; i < data.nuclide.size(); i++)
    {
        if(data.nuclide[i].isEmpty()) continue;
        const QString x = data.nuclide[i] + (qIsNaN(data.s[i]) ? QString() : QString(" (S = %1 пА/МБк)").arg(data.s[i], 0, 'g', 6));
        if(!nucs.contains(x)) nucs << x;
    }
    if(!nucs.isEmpty()) lines << "Нуклид: " + nucs.join("; ");
    // диапазоны: время на каждом и фон (последнее значение)
    QStringList ranges;
    QMap<QString, double> rangeTime, rangeBg;
    QStringList order;
    for(int i = 0; i < data.range.size(); i++)
    {
        const QString r = rangeTitle(data.range[i]);
        if(r.isEmpty()) continue;
        if(!order.contains(r)) order << r;
        if(i > 0) rangeTime[r] += data.t[i] - data.t[i - 1];
        if(!qIsNaN(data.bg[i])) rangeBg[r] = data.bg[i];
    }
    int changes = 0;
    for(int i = 1; i < data.range.size(); i++) if(data.range[i] != data.range[i - 1]) changes++;
    for(const QString& r : order)
    {
        ranges << QString("%1 - %2%3").arg(r).arg(durationText(qRound64(rangeTime.value(r))))
                  .arg(rangeBg.contains(r) ? QString(", фон %1 пА").arg(rangeBg[r], 0, 'g', 5) : QString());
    }
    if(!ranges.isEmpty()) lines << "Диапазон: " + ranges.join("; ") + (changes > 0 ? QString(" (смен: %1)").arg(changes) : QString());
    // напряжение: диапазон значений
    double hvMin = qInf(), hvMax = -qInf();
    for(double x : data.hv) if(!qIsNaN(x)) { hvMin = qMin(hvMin, x); hvMax = qMax(hvMax, x); }
    if(hvMin <= hvMax)
    {
        lines << (qFuzzyCompare(hvMin, hvMax) ? QString("Напряжение: %1 В").arg(hvMin)
                                               : QString("Напряжение: от %1 до %2 В").arg(hvMin).arg(hvMax));
    }
    lines << (!data.hasOverload ? QString("Перегрузка АЦП: в журнале не записывалась")
              : data.overloadRows > 0 ? QString("<span style='color:rgb(200,40,30)'>Перегрузка АЦП: %1 строк</span>").arg(data.overloadRows)
                                    : QString("Перегрузки АЦП нет"));
    const bool live = growthClock && growthClock->isValid() && growthClock->elapsed() < 10000;
    // путь - коротко (папка сессии и файл), полностью - в подсказке
    labelSummary->setToolTip(QDir::toNativeSeparators(data.path));
    const QFileInfo pathInfo(data.path);
    if(data.reconnects > 0)
    {
        lines << QString("<span style='color:rgb(200,110,20)'>Разрывы связи: %1 (всего %2 с); строк установления после разрыва: %3</span>")
                 .arg(data.reconnects).arg(qRound(data.reconnectGapSec)).arg(data.settlingRows);
    }
    lines << "<span style='color:rgb(120,120,120)'>" + (pathInfo.dir().dirName() + "/" + pathInfo.fileName()).toHtmlEscaped() + "</span>"
             + (live ? QString(" <span style='color:rgb(60,120,230)'>— идёт запись, график обновляется</span>") : QString());
    labelSummary->setText(lines.join("<br>"));
}
