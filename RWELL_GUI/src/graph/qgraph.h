#ifndef QGRAPH_H
#define QGRAPH_H

#include <QWidget>
#include <QtMath>
#include <QVector>
#include <QElapsedTimer>
#include "qcustomplot.h"

namespace Ui {
class QGraph;
}

class QGraph : public QCustomPlot
{
    Q_OBJECT

public:
    explicit QGraph(QWidget *parent = nullptr);
    ~QGraph();

    double back();

    void setYAxisRange(double yMix, double yMax);
    void setTAxisRange(double tMin, double tMax);

    void show();
    // Добавляет точку. График работает как развёртка осциллографа: точки идут слева направо,
    // при выходе за правую границу экран очищается и заполнение начинается с левого края.
    void update(double val);
    void resizeYAxis();
    void setEnabled(bool);
    double getTimeRange();
    double getYMax();
    double getYMin();

    // Автоцентр: ось Y подгоняется под сигнал за последние windowSec секунд
    // (сигнал по центру и целиком по высоте). minHalf - минимальная полувысота шкалы.
    bool autoCenter(double windowSec, double minHalf);
    // Масштаб по Y: factor < 1 - приблизить, > 1 - отдалить (относительно сигнала)
    void zoomY(double factor, double windowSec = 2.0);
    // сдвиг шкалы Y на долю высоты (+ вверх, - вниз)
    void shiftY(double fraction);
    void setYLabel(const QString& label, const QString& units);
    void clearData();
private:
    Ui::QGraph *ui;
    QElapsedTimer timer;
    bool enabled = true;
    double lastValue = 0;
    QString units;

    // t axis (текущая "страница" развёртки)
    double tMin = 0;
    double tMax = 1;

    // y axis
    double yMin = 0;
    double yMax = 100;
private:
    bool signalRange(double windowSec, double &lo, double &hi);
    void resetData();
    void setupGraph();
signals:
    // шкала Y изменилась (перетаскивание мышью, кнопки, автоцентр) - обновить поля мин./макс.
    void yRangeChanged();

private slots:
    void showPointToolTip(QMouseEvent*);
    void onYAxisRangeChanged(const QCPRange& r);
private:
    QCPItemTracer* hoverTracer = nullptr; // кружок на точке кривой под мышью
};

#endif // QGRAPH_H
