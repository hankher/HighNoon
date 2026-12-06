#pragma once

#include <algorithm>
#include <array>
#include <cstdio>
#include <ostream>

class FrameProfiler {
public:
    void sample(double start,double end,bool duel) {
        renderMs=(end-start)*1000;
        if (!duel) { last=0; return; }
        if (last>0) {
            const double interval=end-last;
            intervalSum+=interval;
            renderSum+=renderMs;
            peak=std::max(peak,interval*1000);
            const auto bin=static_cast<std::size_t>(std::min(249.,interval*1000));
            ++histogram[bin];
            ++count;
            fps+=.12*(1/std::max(.001,interval)-fps);
        }
        last=end;
    }

    void describe(char* destination,std::size_t size) const {
        std::snprintf(destination,size,"%.1f FPS | %.2f ms",fps,renderMs);
    }

    void report(std::ostream& log) const {
        if (!count) return;
        unsigned cumulative=0;
        std::size_t p95=0;
        while (p95+1<histogram.size() && (cumulative+=histogram[p95])<count*.95) ++p95;
        log<<"Duel profiling: intervals="<<count<<" fps="<<count/intervalSum
           <<" mean_interval_ms="<<intervalSum*1000/count<<" p95_bucket_ms="<<p95
           <<" max_interval_ms="<<peak<<" mean_render_ms="<<renderSum/count<<'\n';
    }

private:
    std::array<unsigned,250> histogram{};
    unsigned count=0;
    double fps=60,last=0,intervalSum=0,renderSum=0,renderMs=0,peak=0;
};
