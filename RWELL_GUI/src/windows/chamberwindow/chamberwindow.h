#ifndef CHAMBERWINDOW_H
#define CHAMBERWINDOW_H

#include <QDialog>
#include <QTimer>
#include <QtMath>
#include <QFont>
#include <QString>
#include "qgraph.h"
#include "scansessionfile.h"
#include "averagecalculator.h"
#include "settingswindow.h"
#include "settings.h"

#include "rwell_client.h"
#include "rwellcalibration.h"
#include <QTabWidget>
#include <QCheckBox>
#include <QSpinBox>
#include <QElapsedTimer>
#include <QVector>
#include <atomic>

class WidgetActivityTab;
class WidgetCurrentTab;
class WidgetHalfLifeTab;
class WidgetGasTab;

namespace Ui {
class ChamberWindow;
}

class ChamberWindow : public QDialog
{
    Q_OBJECT

public:
    explicit ChamberWindow(QWidget *parent = nullptr);
    ~ChamberWindow() override;
    void show();

private:
    void setupClient();
    void setupSettingsButton();
    void setupConnectWidget();

    // connect widget callbacks
    void enableMainWindow();
    void disableMainWindow();
    // message received callback
    void updateWindowData();

private slots:
    void update();
    void onFrameQueued();
    void onAutoCenter();
    void onZoomIn();
    void onZoomOut();
    void onShiftUp();
    void onShiftDown();
    void onTabChanged(int index);
    void onGasGraphChanged(int selection);
    void onAveragingChanged();

    void on_pushButton_startGraph_clicked();

    void on_lineEdit_graphHorizontalRange_editingFinished();

    void on_lineEdit_graphVerticalMin_editingFinished();

    void on_lineEdit_graphVerticalMax_editingFinished();

    void on_pushButton_resetScales_clicked();

    void on_pushButton_noiseMeasure_clicked();

    void on_pushButton_noiseReset_clicked();

    void on_lineEdit_BqPerCountLow_editingFinished();

    void on_lineEdit_BqPerCountHigh_editingFinished();

    void on_lineEdit_BqPerCountMedium_editingFinished();

    void on_pushButton_settings_clicked();

private:
    void setStartStyle(QPushButton*, QString);
    void setStopStyle(QPushButton*, QString);

    // buttons texts
    QString graphButtonStartText; // graph
    QString graphButtonStopText;
    QString noiseButtonStartText; // noise
    QString noiseButtonStopText;

    void noiseUpdate(int noiseCount);
    void logFileUpdate();

    // двухступенчатая калибровка: отсчёты -> пА (по чувствительности) -> МБк (по нуклиду)
    void setupMeasurementTabs();
    void setupGraphButtons();
    void updateWindowTitle();
    void refreshGraphAxisEdits();
    RWELLCalibration calib;
    QTabWidget* tabs = nullptr;
    WidgetActivityTab* activityTab = nullptr;
    WidgetCurrentTab* currentTab = nullptr;
    WidgetHalfLifeTab* halfLifeTab = nullptr;
    WidgetGasTab* gasTab = nullptr;
    QCheckBox* checkAveraging = nullptr;
    QSpinBox* spinAveraging = nullptr;
    QVector<double> avgBuffer;         // ток, пА, для скользящего среднего
    std::atomic<bool> framePending{false};
    int lastRange = -1;
    // автопереподключение: что было до обрыва, установление после восстановления
    int hvTargetBeforeLoss = 0;
    int rangeBeforeLoss = -1;
    bool reconnectSettling = false;      // после восстановления: ждём высокое и 30 с установления
    QElapsedTimer reconnectReadyClock;   // с момента, когда высокое вышло на уставку
    bool reconnectReadyTiming = false;
    QElapsedTimer linkNoteClock;         // напоминание о прогреве после долгого перерыва
    bool linkNoteActive = false;
    qint64 lastFrameWallMs = 0;          // время последнего кадра
    qint64 lastFrameBeforeLossMs = 0;    // последний кадр перед обрывом (длительность разрыва)
    void updateReconnectSettling();
    QElapsedTimer rangeClock;          // время с последней смены чувствительности
    double currentPA = 0;              // ток без сглаживания, пА
    double shownPA = 0;                // ток для показа (скользящее среднее), пА
    double shownMBq = 0;               // активность для показа, МБк
    bool activityValid = false;
    int fwMajor = -1, fwMinor = -1;
    // график: что показывать (выбирается вкладкой под графиком)
    enum GraphMode { GraphActivity, GraphCurrent, GraphPT, GraphP, GraphT };
    GraphMode graphMode = GraphActivity;
    void setGraphMode(GraphMode mode);
    bool graphCurrentNA = false;        // ток на графике в нА (больше 1000 пА)
    class QLabel* labelOverload = nullptr; // предупреждение о выходе за границу АЦП
    // автовыбор чувствительности: >95 % шкалы АЦП - на менее чувствительную,
    // сигнал уместится на более чувствительной (<50 % шкалы) 3 с - на неё
    class QCheckBox* checkAutoRange = nullptr;
    class QHBoxLayout* scaleRow2 = nullptr;   // вторая строка над графиком (шкала, когда не помещается в первую)
    bool scaleInRow1 = false;
    void placeScaleFields();
    QElapsedTimer autoLowClock;          // сколько сигнал держится низким
    bool autoLowTiming = false;
    int autoRequested = -1;              // запрошенная чувствительность (ждём подтверждения)
    void autoRange(int range, int code);
    void setupAutoRange();
    int gasRejectedMs = 0;              // сколько подряд отбрасываются выбросы P/T
    qint64 gasLastMs = 0;
    // P и t для оценки массы газа (P/T), усреднение по времени
    struct GasSample { qint64 ms; double p; double t; };
    QVector<GasSample> gasBuffer;
    QElapsedTimer gasClock;
    double gasP = 0, gasT = 0, gasDevPercent = 0;
    bool gasValid = false;
    class WidgetValue* widgetGas = nullptr;
    void updateGas();
private:

    RWELLClient* client = nullptr;
    Ui::ChamberWindow *ui;
    SettingsWindow* settingsWindow = new SettingsWindow();
    class WidgetDeviceSettings* deviceSettings = nullptr;
    void updateRangeLimits();
    QTimer* timer = nullptr;

    int id = 0;

    // Graph
    QGraph* graph = nullptr;
    double yGraphMaxRange = 90000; // was 9000000
    double yGraphMinRange = -90000;
    double tGraphRange = 20;
    const int maxVoltage = 500;

    // MBq per count
    double BqPerCountLow = 1;
    double BqPerCountMedium = 1;
    double BqPerCountHigh = 1;
    double BqPerCount = BqPerCountLow;

    // write to file
    ScanSessionFile session;

    // average calculator
    AverageCalculator averageCalulator;

    // start graph button state
    bool graphStarted = 1;
    bool noiseMeasurementStarted = 0;

    // font
    QFont buttonsFont;

    // received data
    int8_t sensitivity = 0;
    int currDoseRate = 0;
    int currVoltage = 0; // debug !!!! 50
    int currPressure = 0;
    int currTemperature = 0;
    int currRawPressure = 0;
    int currRawTemperature = 0;
    double currentActivity          = 0;
    double currentActivityWithNoise = 0;

    // average activity
    int averageDoseCountSaved = 0;
    int noiseCount_lowSense = 0;
    int noiseCount_mediumSense = 0;
    int noiseCount_highSense = 0;
    int noiseCount = 0;
private:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *) override;
};

#endif // CHAMBERWINDOW_H
