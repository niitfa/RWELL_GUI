#ifndef TIMEDAVERAGE_H
#define TIMEDAVERAGE_H

#include <QElapsedTimer>
#include <QtMath>

// Среднее и СКО по точкам за заданное время (алгоритм Уэлфорда).
class TimedAverage
{
public:
    void start(int durationMs)
    {
        duration = durationMs;
        n = 0;
        mean = 0;
        m2 = 0;
        running = true;
        clock.start();
    }
    void stop() { running = false; }
    bool isRunning() const { return running; }
    // добавляет точку; возвращает true, когда время вышло (замер завершён)
    bool add(double v)
    {
        if(!running)
        {
            return false;
        }
        n++;
        const double d = v - mean;
        mean += d / n;
        m2 += d * (v - mean);
        if(clock.elapsed() >= duration)
        {
            running = false;
            return true;
        }
        return false;
    }
    bool timeUp() const { return running && clock.elapsed() >= duration; }
    int count() const { return n; }
    double average() const { return mean; }
    double sd() const { return n > 1 ? qSqrt(m2 / (n - 1)) : 0.0; }
    double sem() const { return n > 1 ? sd() / qSqrt(n) : 0.0; }
    int elapsedMs() const { return running ? static_cast<int>(clock.elapsed()) : duration; }
    int durationMs() const { return duration; }
private:
    QElapsedTimer clock;
    int duration = 0;
    int n = 0;
    double mean = 0;
    double m2 = 0;
    bool running = false;
};

#endif // TIMEDAVERAGE_H
