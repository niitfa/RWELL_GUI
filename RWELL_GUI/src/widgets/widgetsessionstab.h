#ifndef WIDGETSESSIONSTAB_H
#define WIDGETSESSIONSTAB_H

#include <QWidget>
#include <QVector>
#include <QStringList>
#include <QDateTime>
#include <QMap>

class QListWidget;
class QComboBox;
class QPushButton;
class QLabel;
class QCustomPlot;

// Сервисная вкладка "Сессии": просмотр сохранённых журналов (Рабочий стол/RWELL_SESSIONS).
// Список сессий слева, график выбранной величины от времени справа, сводка под графиком.
// Живой график и запись не затрагиваются.
class WidgetSessionsTab : public QWidget
{
    Q_OBJECT
public:
    explicit WidgetSessionsTab(QWidget* parent = nullptr);

    // папка журналов - та же, куда пишет ScanSessionFile
    static QString sessionsRoot();

    // прочитанный журнал
    struct Data
    {
        QString path;
        QString error;
        QMap<QString, QString> header;         // строки шапки "ключ,значение"
        QStringList columns;                   // имена числовых столбцов, найденных в файле
        QVector<double> t;                     // с от первой строки
        QMap<QString, QVector<double> > values; // столбец -> значения
        QStringList range;                     // диапазон в каждой строке
        QStringList nuclide;
        QVector<double> s;                     // S, пА/МБк
        QVector<double> bg;                    // фон, пА
        QVector<double> hv;                    // напряжение, В
        int overloadRows = 0;
        int reconnects = 0;                    // разрывы связи (столбец Link, с версии 1.7.4)
        double reconnectGapSec = 0;            // суммарная длительность разрывов, с
        int settlingRows = 0;                  // строки установления после разрыва
        bool hasOverload = false;              // в старых журналах столбца перегрузки нет
        QDateTime start;
        QDateTime end;
    };

protected:
    void showEvent(class QShowEvent* e) override;

private slots:
    void refreshList();
    void onOpenFile();
    void onSessionSelected();
    void onQuantityChanged();
    void onFitAll();
    void checkGrowth();   // файл, в который идёт запись, вырос - перечитать

private:
    void load(const QString& path);
    void plot();
    void showSummary();
    static Data parse(const QString& path);
    static QString quickInfo(const QString& path);

    QListWidget* list;
    QPushButton* buttonRefresh;
    QPushButton* buttonOpen;
    QComboBox* comboQuantity;
    QPushButton* buttonFitAll;
    QCustomPlot* plotWidget;
    QLabel* labelSummary;
    QLabel* labelStatus;

    Data data;
    bool loading = false;
    int loadSerial = 0;
    // слежение за открытым файлом: если в него идёт запись, график обновляется сам
    class QTimer* watchTimer = nullptr;
    qint64 loadedSize = -1;
    bool reloading = false;              // перечитывание того же файла: масштаб, выбранный мышью, сохраняется
    double fittedXLower = 0, fittedXUpper = 0;
    class QElapsedTimer* growthClock = nullptr;   // когда файл последний раз вырос
    bool listedOnce = false;
};

#endif // WIDGETSESSIONSTAB_H
