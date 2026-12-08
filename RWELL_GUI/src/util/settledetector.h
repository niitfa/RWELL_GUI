#ifndef SETTLEDETECTOR_H
#define SETTLEDETECTOR_H

#include <QElapsedTimer>
#include <QVector>
#include <QPair>
#include <QtMath>

// Ожидание успокоения сигнала (например, после переключения чувствительности).
// Не раньше kMinMs: сравниваются средние за две соседние секунды; сигнал успокоился,
// когда их разница не больше разброса отдельных точек (СКО). Не дольше kTimeoutMs.
class SettleDetector
{
public:
    enum { kMinMs = 3000, kWindowMs = 1000, kTimeoutMs = 20000, kMinPoints = 5 };

    void start()
    {
        clock.start();
        samples.clear();
        done = false;
        timedOut = false;
    }
    bool isSettled() const { return done; }
    bool isTimedOut() const { return timedOut; }
    qint64 elapsedMs() const { return clock.isValid() ? clock.elapsed() : 0; }

    // добавляет точку; true - сигнал успокоился (или вышло время)
    bool add(double v)
    {
        if(done)
        {
            return true;
        }
        const qint64 t = clock.elapsed();
        samples.push_back(qMakePair(t, v));
        while(!samples.isEmpty() && samples.first().first < t - 2 * kWindowMs)
        {
            samples.pop_front();
        }
        if(t >= kTimeoutMs)
        {
            done = true;
            timedOut = true;
            return true;
        }
        if(t < kMinMs)
        {
            return false;
        }
        double sa = 0, sb = 0, s2 = 0;
        int na = 0, nb = 0;
        for(const auto& p : samples)
        {
            if(p.first > t - kWindowMs) { sa += p.second; na++; }
            else { sb += p.second; nb++; }
        }
        if(na < kMinPoints || nb < kMinPoints)
        {
            return false;
        }
        const double ma = sa / na, mb = sb / nb;
        for(const auto& p : samples)
        {
            const double m = (p.first > t - kWindowMs) ? ma : mb;
            s2 += (p.second - m) * (p.second - m);
        }
        const double sd = qSqrt(s2 / qMax(1, na + nb - 2));
        if(qAbs(ma - mb) <= sd)
        {
            done = true;
        }
        return done;
    }
private:
    QElapsedTimer clock;
    QVector<QPair<qint64, double> > samples;
    bool done = false;
    bool timedOut = false;
};

#endif // SETTLEDETECTOR_H
