#ifndef WIDGETGASTAB_H
#define WIDGETGASTAB_H

#include <QWidget>
#include <QLineEdit>
#include <QLabel>
#include <QSpinBox>
#include <QElapsedTimer>
#include "rwellcalibration.h"

// Сервисная вкладка "Газ": P/T как мера массы газа в герметичной камере,
// опорное значение при первоначальной заправке, отклонение от него.
class WidgetGasTab : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetGasTab(RWELLCalibration* calibration, QWidget* parent = nullptr);
    // усреднённые P (ат) и t (°C); valid=false - данных ещё нет
    void onGas(bool valid, double pAt, double tC, double windowSec);
    // что показывать на графике на этой вкладке: 0 - P/T, 1 - P, 2 - T
    int graphSelection() const;
    // диагностика: значения из кадра прибора как есть (P, ат*10000; t, °C*100) и сырые коды датчиков
    void onRawFrame(int p, int t, int pRaw, int tRaw);

signals:
    void calibrationChanged();
    void gasWindowChanged();
    void graphSelectionChanged(int selection);

private slots:
    void onGasSetReference();
    void onGasTakeCurrent();
    void onGasReset();
    void onGasWindowChanged(int sec);

private:
    void refreshGas();
    RWELLCalibration* calib;
    QLabel* labelGasNow;
    QLabel* labelGasRef;
    QLabel* labelGasDev;
    QLineEdit* editGasP;
    QLineEdit* editGasT;
    QLineEdit* editGasNote;
    QSpinBox* spinGasWindow;
    class QComboBox* comboGraph;
    QLabel* labelRaw;
    QElapsedTimer rawClock;          // с первого кадра
    QElapsedTimer rawShowClock;      // обновление надписи не чаще 4 раз в секунду
    int lastP = 0, lastT = 0, lastPRaw = 0, lastTRaw = 0;
    qint64 changedP = -1, changedT = -1, changedPRaw = -1, changedTRaw = -1; // когда менялись, мс
    bool rawStarted = false;
    bool gasValid = false;
    double gasP = 0, gasT = 0;
};

#endif // WIDGETGASTAB_H
