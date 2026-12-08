#pragma once
#include <cstddef>
#include <iosfwd>

// ---------------------------------------------------------------------------
// ResourceStats: one log line that says where the memory is, for the test matrix of
// step 8.1 (low-end / mid / high-end devices) and for the low-memory handler.
//   [Resources] <label>: TextureManager 58 items 41.3 MB | AudioManager 10 items 2.1 MB |
//   total 43.4 MB | loader peak in flight 12.1 MB | process 180.2 MB (peak 210.5 MB)
// The sizes of the resources are the decoded CPU-side bytes the managers report (a
// texture is width x height x 4, which is also about what the GPU keeps). The process
// numbers are the resident set (Android / Linux: /proc/self/status, Windows: working
// set), 0 where the platform does not say. Compiled out with ASSET_TIMER_ENABLED 0.
// Main thread only.
// ---------------------------------------------------------------------------
class ResourceStats
{
public:
    // total bytes of every loaded resource of every manager
    static size_t getResourceBytes();

    // resident memory of the process now and at its peak; 0 when unknown
    static size_t getProcessBytes();
    static size_t getProcessPeakBytes();

    static void logSnapshot(const char* strLabel);

    // What the metrics record about the resources: memory per kind of resource (by manager name),
    // and the state of the background loader.
    struct Sample
    {
        double textureMB = 0.0;
        double audioMB = 0.0;
        double fontMB = 0.0;
        double shaderMB = 0.0;
        double dataAssetMB = 0.0;
        double otherMB = 0.0;        // a manager this class does not know by name
        double resourcesMB = 0.0;    // all of the above
        double inFlightMB = 0.0;     // decoded bytes waiting for the main thread
        unsigned queued = 0;
        unsigned running = 0;
        unsigned waiting = 0;
    };

    // walks the managers once: O(M + R); main thread only
    static Sample sample();

    // the CSV columns of a Sample, both start with a comma so they append to a row:
    // ",TextureMB,AudioMB,FontMB,ShaderMB,DataAssetMB,OtherMB,ResourcesMB,LoaderInFlightMB,LoaderQueued,LoaderRunning,LoaderWaiting"
    static const char* csvColumns();
    static void writeCsv(std::ostream& out, const Sample& sample);
};
