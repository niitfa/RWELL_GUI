#include "qgraph.h"
#include "ui_qgraph.h"
#include <QToolTip>

QGraph::QGraph(QWidget *parent) :
    QCustomPlot(parent),
    ui(new Ui::QGraph)
{
    connect(this, SIGNAL(mouseMove(QMouseEvent*)), this,SLOT(showPointToolTip(QMouseEvent*)));
    // сдвиг шкалы по вертикали - перетаскиванием мышью (время не двигается, развёртка идёт как шла)
    this->setInteraction(QCP::iRangeDrag, true);
    this->axisRect()->setRangeDrag(Qt::Vertical);
    this->axisRect()->setRangeDragAxes(nullptr, this->QCustomPlot::yAxis);
    this->setCursor(Qt::SizeVerCursor);
    connect(this->QCustomPlot::yAxis, SIGNAL(rangeChanged(QCPRange)), this, SLOT(onYAxisRangeChanged(QCPRange)));
    ui->setupUi(this);
    this->setYLabel("Активность", "МБк");
    this->QCustomPlot::xAxis->setLabel("Время, c");
    this->setupGraph();
    this->timer.start();
}

QGraph::~QGraph()
{
    delete ui;
}

double QGraph::back()
{
    return this->lastValue;
}

void QGraph::show()
{
    int width = parentWidget()->geometry().width();
    int height = parentWidget()->geometry().height();
    // отступ 6 пикс. внутри карточки графика (рамка карточки остаётся видна)
    const int m = 6;
    this->setGeometry(m, m, width - 2 * m, height - 2 * m);
    this->QCustomPlot::setBackground(QBrush(QColor("#fafafa"))); // как фон карточек (uistyle.h)
    this->QCustomPlot::show();
}

void QGraph::update(double val)
{
    if(!this->enabled || !this->QCustomPlot::graphCount())
    {
        return;
    }
    // время от начала (возобновления) графика, с
    const double t = static_cast<double>(this->timer.nsecsElapsed()) * 1e-9;

    // вышли за правую границу: очищаем экран и идём слева направо заново
    const double span = this->tMax - this->tMin;
    if(span > 0 && t >= this->tMax)
    {
        const double pages = std::floor((t - this->tMin) / span);
        this->tMin += pages * span;
        this->tMax = this->tMin + span;
        this->QCustomPlot::graph(0)->data()->clear();
        this->QCustomPlot::xAxis->setRange(this->tMin, this->tMax);
    }
    this->QCustomPlot::graph(0)->addData(t, val);
    this->lastValue = val;
    this->QCustomPlot::replot(QCustomPlot::rpQueuedReplot);
}

void QGraph::resizeYAxis()
{
}

void QGraph::setYAxisRange(double yMin, double yMax)
{
    this->yMin = yMin;
    this->yMax = yMax;
    this->QCustomPlot::yAxis->setRange(this->yMin, this->yMax);
    this->QCustomPlot::replot();
}

void QGraph::setTAxisRange(double tMin, double tMax)
{
    this->tMin = tMin;
    this->tMax = tMax;
    this->QCustomPlot::xAxis->setRange(this->tMin, this->tMax);
    this->QCustomPlot::replot();
}

void QGraph::setEnabled(bool enabled)
{
    if(enabled && !this->enabled)
    {
        this->resetData();
    }
    this->enabled = enabled;
}

double QGraph::getTimeRange()
{
    return this->tMax - this->tMin;
}

double QGraph::getYMax()
{
    return this->yMax;
}

double QGraph::getYMin()
{
    return this->yMin;
}

bool QGraph::signalRange(double windowSec, double &lo, double &hi)
{
    if(!this->QCustomPlot::graphCount())
    {
        return false;
    }
    const double t = static_cast<double>(this->timer.nsecsElapsed()) * 1e-9;
    bool found = false;
    auto data = this->QCustomPlot::graph(0)->data();
    for(auto it = data->constBegin(); it != data->constEnd(); ++it)
    {
        if(it->key < t - windowSec)
        {
            continue;
        }
        if(!found)
        {
            lo = hi = it->value;
            found = true;
        }
        else
        {
            lo = qMin(lo, it->value);
            hi = qMax(hi, it->value);
        }
    }
    return found;
}

bool QGraph::autoCenter(double windowSec, double minHalf)
{
    double lo = 0, hi = 0;
    if(!signalRange(windowSec, lo, hi))
    {
        return false;
    }
    const double center = 0.5 * (lo + hi);
    // сигнал занимает ~80% высоты; для ровной линии - минимальный размах
    double half = 0.5 * (hi - lo) / 0.8;
    if(half < minHalf)
    {
        half = minHalf;
    }
    this->setYAxisRange(center - half, center + half);
    return true;
}

void QGraph::zoomY(double factor, double windowSec)
{
    double lo = 0, hi = 0;
    double center = 0.5 * (this->yMin + this->yMax);
    if(signalRange(windowSec, lo, hi))
    {
        center = 0.5 * (lo + hi);
    }
    double half = 0.5 * (this->yMax - this->yMin) * factor;
    if(half < 1e-9)
    {
        half = 1e-9;
    }
    this->setYAxisRange(center - half, center + half);
}

void QGraph::shiftY(double fraction)
{
    const double d = (this->yMax - this->yMin) * fraction;
    this->setYAxisRange(this->yMin + d, this->yMax + d);
}

void QGraph::setYLabel(const QString &label, const QString &u)
{
    this->units = u;
    this->QCustomPlot::yAxis->setLabel(label + ", " + u);
    this->QCustomPlot::replot();
}

void QGraph::clearData()
{
    if(this->QCustomPlot::graphCount())
    {
        this->QCustomPlot::graph(0)->data()->clear();
        this->QCustomPlot::replot();
    }
}

void QGraph::resetData()
{
    this->clearData();
    const double tAxisRange = this->tMax - this->tMin;
    this->tMin = 0;
    this->tMax = tAxisRange;
    this->timer.restart();
    this->setTAxisRange(tMin, tMax);
}

void QGraph::setupGraph()
{
    if(!this->QCustomPlot::graphCount())
    {
        this->QCustomPlot::addGraph();
        QPen pen;
        pen.setColor(QColor(0, 100, 0));
        pen.setWidth(2);
        this->QCustomPlot::graph(0)->setPen(pen);
    }
}

void QGraph::showPointToolTip(QMouseEvent * event)
{
    // значение кривой под мышью: ближайшая точка видимой кривой не дальше 12 пикс. от курсора -
    // подсказка сразу у курсора и кружок на точке; вне кривой подсказка скрывается
    const QPoint pos = event->pos();
    double bestDist = 12.0;
    QCPGraph* bestGraph = nullptr;
    double bestKey = 0, bestValue = 0;
    for(int i = 0; i < this->QCustomPlot::graphCount(); i++)
    {
        QCPGraph* g = this->QCustomPlot::graph(i);
        if(!g->visible() || g->data()->isEmpty())
        {
            continue;
        }
        // точки в полосе ±12 пикс. по горизонтали от курсора
        const double k0 = this->xAxis->pixelToCoord(pos.x() - 12), k1 = this->xAxis->pixelToCoord(pos.x() + 12);
        for(auto it = g->data()->findBegin(qMin(k0, k1), true); it != g->data()->constEnd() && it->key <= qMax(k0, k1); ++it)
        {
            if(qIsNaN(it->value))
            {
                continue; // разрыв кривой (нет данных)
            }
            const double px = this->xAxis->coordToPixel(it->key), py = this->yAxis->coordToPixel(it->value);
            const double d = qSqrt((px - pos.x()) * (px - pos.x()) + (py - pos.y()) * (py - pos.y()));
            if(d < bestDist)
            {
                bestDist = d;
                bestGraph = g;
                bestKey = it->key;
                bestValue = it->value;
            }
        }
    }
    if(!hoverTracer)
    {
        hoverTracer = new QCPItemTracer(this);
        hoverTracer->setStyle(QCPItemTracer::tsCircle);
        hoverTracer->setSize(8);
        hoverTracer->setPen(QPen(QColor(45, 55, 75), 1.5));
        hoverTracer->setBrush(Qt::white);
        hoverTracer->setInterpolating(false);
        hoverTracer->setVisible(false);
    }
    if(!bestGraph)
    {
        if(hoverTracer->visible())
        {
            hoverTracer->setVisible(false);
            QToolTip::hideText();
            this->QCustomPlot::replot(QCustomPlot::rpQueuedReplot);
        }
        return;
    }
    hoverTracer->setGraph(bestGraph);
    hoverTracer->setGraphKey(bestKey);
    hoverTracer->setPen(QPen(bestGraph->pen().color(), 1.5));
    hoverTracer->setVisible(true);
    const QString unit = this->units;
    QString text = QString("%1 %2\nt = %3 с").arg(QString::number(bestValue, 'g', 6)).arg(unit).arg(bestKey, 0, 'f', 2);
    if(false && !bestGraph->name().isEmpty())
    {
        text = bestGraph->name() + ": " + text;
    }
    QToolTip::showText(event->globalPos(), text, this);
    this->QCustomPlot::replot(QCustomPlot::rpQueuedReplot);
}

void QGraph::onYAxisRangeChanged(const QCPRange &r)
{
    // запоминаем шкалу, на которую перетащили: autoCenter, zoomY и т.п. считают от неё
    this->yMin = r.lower;
    this->yMax = r.upper;
    emit yRangeChanged();
}
