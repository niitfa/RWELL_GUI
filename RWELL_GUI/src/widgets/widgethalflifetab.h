#ifndef WIDGETHALFLIFETAB_H
#define WIDGETHALFLIFETAB_H

#include <QWidget>
#include <QVector>
#include <QElapsedTimer>
#include "rwellcalibration.h"
#include "settledetector.h"

class QPushButton;
class QDoubleSpinBox;
class QLabel;
class QTableWidget;
class QCustomPlot;

// Вкладка "Нуклид по T½": период полураспада по спаду тока источника в камере и сравнение с библиотекой.
// Ток за вычетом фона усредняется по 1 с; через ln(I) от времени проводится прямая с общим наклоном
// (постоянная распада) и своим уровнем для каждого участка на одном диапазоне - расхождение калибровок
// диапазонов на результат не влияет. Переход после смены диапазона и перегрузка АЦП в расчёт не берутся.
class WidgetHalfLifeTab : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetHalfLifeTab(RWELLCalibration* calibration, QWidget* parent = nullptr);

    // кадр: диапазон, ток без вычета фона (пА), перегрузка АЦП
    void onFrame(int range, double rawCurrentPA, bool overload);
    void stopAll(const QString& reason);
    // обрыв связи при автопереподключении: замер не прерывается, после восстановления начинается новый участок
    void connectionLost();
    bool isRunning() const { return running; }
    // автовыбор диапазона во время замера (своя галочка вкладки; общая - для измерения активности)
    bool autoRangeEnabled() const;

    struct LibEntry { const char* name; double seconds; };
    static const QVector<LibEntry>& library();
    static QString formatDuration(double seconds, int digits = 4);
    // период полураспада по имени нуклида ("F-18", "F18", "18F", "Tc-99m", "99mTc"); 0 - нет в библиотеке
    static double halfLifeSeconds(const QString& name);

signals:
    // выбрать нуклид на вкладке "Активность"
    void nuclideChosen(const QString& name);

private slots:
    void onStartClicked();
    void onChooseClicked();

private:
    struct Bin { double t; double i; };          // среднее за 1 с: время от начала (с), ток (пА)
    struct Segment { int range; QVector<Bin> bins; };
    struct Fit
    {
        bool ok = false;
        double lambda = 0, sigma = 0;            // 1/с
        double curv = 0, curvSigma = 0;          // квадратичный член (проверка на одну экспоненту)
        QVector<double> level;                   // уровень ln(I) каждого участка (по used)
        QVector<int> used;                       // индексы участков, вошедших в подгонку
        int points = 0;
    };

    void finishBin();
    Fit fit() const;
    void updateView();
    void updatePlot(const Fit& f);
    void updateCandidates(const Fit& f);
    void setRunning(bool r);

    RWELLCalibration* calib;
    QPushButton* buttonStart;
    QDoubleSpinBox* spinTarget;
    class QCheckBox* checkAuto;
    QLabel* labelResult;
    QLabel* labelInfo;
    QLabel* labelWarn;
    QTableWidget* table;
    QPushButton* buttonChoose;
    QCustomPlot* plot;

    bool running = false;
    QElapsedTimer clock;
    QVector<Segment> segments;
    int curRange = -1;
    bool settling = false;
    SettleDetector settle;
    double binSum = 0;
    int binN = 0;
    double binStart = 0;
    int skippedOverload = 0;
    int skippedNonPositive = 0;
    qint64 lastViewMs = 0;
};

#endif // WIDGETHALFLIFETAB_H
