#pragma once
#include "Bubble.h"

// Static utility class: computes visual descriptors, manages XML metadata cache,
// and provides the distance function used by reorganize mode.
class FeatureExtractor {
public:
    static constexpr int     FEATURE_COUNT = 6;
    static const char* const FEATURE_NAMES[FEATURE_COUNT];

    // Load features from XML if cache is valid; otherwise compute and save.
    static void  processImage(Bubble& b, const string& xmlPath);
    static void  processVideo(Bubble& b, const string& xmlPath);

    // Normalised Euclidean distance across all image features (returns 1e9 for videos).
    static float computeDistance(const Bubble& a, const Bubble& b);

    // Returns a single feature value by index (used by reorganize mode sorting).
    static float getFeatureValue(const Bubble& b, int idx);
};
