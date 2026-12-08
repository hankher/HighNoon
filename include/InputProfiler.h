#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <ostream>

class InputProfiler {
    struct Samples {
        std::array<unsigned,501> buckets{};
        unsigned count=0;
        double sum=0,peak=0;

        void add(double ms) {
            ms=std::max(ms,0.);
            ++count;
            sum+=ms;
            peak=std::max(peak,ms);
            ++buckets[static_cast<unsigned>(std::min(ms,500.))];
        }

        void report(std::ostream& log,const char* name) const {
            unsigned p95=0,seen=buckets[0];
            while (seen<count*.95 && p95+1<buckets.size()) seen+=buckets[++p95];
            log<<' '<<name<<"_n="<<count<<' '<<name<<"_avg_ms="<<(count ? sum/count : 0)
               <<' '<<name<<"_p95_bucket_ms="<<p95<<' '<<name<<"_max_ms="<<peak;
        }
    };

public:
    explicit InputProfiler(std::ostream* log) : log(log) {}
    bool enabled() const { return log; }

    void motion(double ageMs) { mouseAge.add(ageMs); }
    void appliedMotion(double ageMs,unsigned count) {
        appliedAge.add(ageMs);
        mergedMoves+=count-1;
    }
    void button(double ageMs,bool down) {
        buttonAge.add(ageMs);
        if (down) ++presses; else ++releases;
    }
    void tick(double ageMs,std::int64_t queued) {
        timerAge.add(ageMs);
        maxPendingTicks=std::max(maxPendingTicks,queued);
    }
    void batch(unsigned count,unsigned ticks,bool more) {
        maxBatch=std::max(maxBatch,count);
        maxBatchTicks=std::max(maxBatchTicks,ticks);
        if (more) ++boundedBatches;
    }
    void frame(double begin,double sampled,double swapStarted,double end) {
        renderTime.add((swapStarted-begin)*1000);
        swapTime.add((end-swapStarted)*1000);
        sampleToPresent.add((end-sampled)*1000);
        if (lastPresent>0) frameTime.add((end-lastPresent)*1000);
        lastPresent=end;
    }

    void report() const {
        if (!log) return;
        *log<<"Input queue: max_events_per_batch="<<maxBatch<<" max_ticks_per_batch="<<maxBatchTicks
            <<" max_pending_timer_ticks="<<maxPendingTicks<<" bounded_batches="<<boundedBatches
            <<" motion_merged="<<mergedMoves<<" button_down="<<presses<<" button_up="<<releases;
        mouseAge.report(*log,"motion_event_age");
        appliedAge.report(*log,"applied_motion_age");
        buttonAge.report(*log,"button_event_age");
        timerAge.report(*log,"timer_event_age");
        *log<<'\n'<<"Input frames:";
        frameTime.report(*log,"frame_interval");
        renderTime.report(*log,"render_cpu");
        swapTime.report(*log,"flip_wait");
        sampleToPresent.report(*log,"late_sample_to_flip_return");
        *log<<'\n';
    }

private:
    std::ostream* log;
    Samples mouseAge,appliedAge,buttonAge,timerAge,frameTime,renderTime,swapTime,sampleToPresent;
    unsigned maxBatch=0,maxBatchTicks=0,boundedBatches=0,mergedMoves=0,presses=0,releases=0;
    std::int64_t maxPendingTicks=0;
    double lastPresent=0;
};
