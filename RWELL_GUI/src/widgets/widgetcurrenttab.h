#ifndef WIDGETCURRENTTAB_H
#define WIDGETCURRENTTAB_H

#include <QWidget>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QCheckBox>
#include <QProgressBar>
#include "rwellcalibration.h"
#include "settledetector.h"
#include "timedaverage.h"
#include <QVector>
#include <QPair>
#include <QElapsedTimer>

// Сервисная вкладка "Ток": коэффициенты k (А/отсч.) и фон без источника (пА) для каждой чувствительности.
// Фон обычно меряется кнопкой на вкладке "Активность" (все три чувствительности);
// здесь - замер на текущей чувствительности (поверка по источнику тока).
class WidgetCurrentTab : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetCurrentTab(RWELLCalibration* calibration, QWidget* parent = nullptr);

    // currentPA - ток без вычета фона
    void onFrame(int range, int counts, double currentPA);
    void stopAll(const QString& reason);
    bool isBackgroundRunning() const;

public slots:
    void refreshTable();

signals:
    void calibrationChanged();
    // переключить диапазон прибора (замер фона по отмеченным диапазонам)
    void requestRange(int range);
    // идёт замер фона - ручное переключение диапазона блокируется
    void backgroundBusy(bool busy);
    void timesChanged();

protected:
    // время подгонки общее для вкладок «Активность» и «Ток» - при показе вкладки перечитывается
    void showEvent(class QShowEvent* e) override;

private slots:
    void onKEdited();
    void onBgClicked();
    void onBgReset();
    void onFitClicked();

private:
    void setButtonRunning(bool running);
    void nextBgRange();
    void finishBg(bool ok, const QString& message);
    void finishFit(bool ok, const QString& message);

    RWELLCalibration* calib;
    QLineEdit* editK[RWELLCalibration::kRanges];
    QLineEdit* editRef[RWELLCalibration::kRanges];
    QPushButton* buttonFit[RWELLCalibration::kRanges];
    QLabel* labelInv[RWELLCalibration::kRanges];   // отсчётов на 1 пА (1 / k), для справки
    QLabel* labelLiveIUnit;
    QLabel* labelLiveNetUnit;
    // подгонка k: ток за вычетом фона, накопленный за время замера
    TimedAverage fitAvg;
    int fitRange = -1;
    double fitRefPA = 0;
    int currentRange = -1;
    QSpinBox* spinFit = nullptr;   // время подгонки, с (QSettings Fit/seconds, общее с вкладкой «Активность»)
    QLabel* labelBg[RWELLCalibration::kRanges];
    QLabel* labelBgWhen[RWELLCalibration::kRanges];
    QLabel* labelRangeMark[RWELLCalibration::kRanges];
    QPushButton* buttonBgReset[RWELLCalibration::kRanges];
    QPushButton* buttonBg;
    QSpinBox* spinBgTime;
    QLabel* labelBgStatus;
    QProgressBar* progress;
    QLabel* labelLiveCounts;
    QLabel* labelLiveI;
    QLabel* labelLiveNet;
    QLabel* labelLegacy;

    bool bgRunning = false;
    int bgRange = -1;
    QVector<int> bgQueue;          // диапазоны, которые осталось измерить
    int bgTotal = 1;
    int bgOriginalRange = -1;      // вернуть после замера
    bool bgOnRange = false;        // прибор уже на bgRange
    QElapsedTimer bgSwitchClock;
    qint64 bgLastRequestMs = 0;
    QStringList bgResults;
    QCheckBox* checkBgRange[RWELLCalibration::kRanges];
    SettleDetector settle;
    TimedAverage bgAvg;
};

#endif // WIDGETCURRENTTAB_H
