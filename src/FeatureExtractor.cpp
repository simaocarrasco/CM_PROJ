#include "FeatureExtractor.h"
#include "ofxCv.h"
#include <algorithm>
#include <cmath>

const char* const FeatureExtractor::FEATURE_NAMES[6] = {
    "Luminance", "Contrast", "Edge Density", "Texture", "Warmness", "Complexity"
};

float FeatureExtractor::getFeatureValue(const Bubble& b, int idx) {
    switch (idx) {
        case 0: return b.meanLuminance;
        case 1: return b.luminanceVariance;
        case 2: return b.edgeDensity * 1000.0f;
        case 3: return b.texture;
        case 4: return b.warmness;
        case 5: return (float)b.orbKeypoints;
        default: return 0.0f;
    }
}

float FeatureExtractor::computeDistance(const Bubble& a, const Bubble& b) {
    if (a.isVideo || b.isVideo) return 1e9f;
    float dLum  = (a.meanLuminance    - b.meanLuminance)     / 255.0f;
    float dVar  = (a.luminanceVariance - b.luminanceVariance) / 3000.0f;
    float dEdge = (a.edgeDensity       - b.edgeDensity)       / 0.3f;
    float dTex  = (a.texture           - b.texture)           / 50.0f;
    float dWarm = (a.warmness          - b.warmness)          / 120.0f;
    float dOrb  = float(a.orbKeypoints - b.orbKeypoints)      / 500.0f;
    return std::sqrt(dLum*dLum + dVar*dVar + dEdge*dEdge + dTex*dTex + dWarm*dWarm + dOrb*dOrb);
}

void FeatureExtractor::processImage(Bubble& b, const string& xmlPath) {
    ofXml xml;
    if (xml.load(xmlPath)) {
        if (xml.getChild("orbKeypoints") && xml.getChild("edgeDensity") &&
            xml.getChild("luminanceVariance")) {
            b.meanLuminance     = xml.getChild("meanLuminance").getFloatValue();
            b.luminanceVariance = xml.getChild("luminanceVariance").getFloatValue();
            b.edgeDensity       = xml.getChild("edgeDensity").getFloatValue();
            b.texture           = xml.getChild("texture").getFloatValue();
            b.warmness          = xml.getChild("warmness").getFloatValue();
            b.orbKeypoints      = xml.getChild("orbKeypoints").getIntValue();
            return;
        }
    }

    ofPixels pix = b.image.getPixels();
    int w = pix.getWidth(), h = pix.getHeight();
    int step = (w * h > 2000000) ? 2 : 1;

    double totalLum = 0, totalLumSq = 0;
    double totalRed = 0, totalBlue = 0;
    double edgeDiffSum = 0;
    long count = 0;

    for (int y = 0; y < h; y += step) {
        for (int x = 0; x < w; x += step) {
            ofColor c  = pix.getColor(x, y);
            float lum  = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
            totalLum   += lum;
            totalLumSq += lum * lum;
            totalRed   += c.r;
            totalBlue  += c.b;
            count++;
            if (x < w - step) {
                ofColor nc = pix.getColor(x + step, y);
                float nl   = 0.299f * nc.r + 0.587f * nc.g + 0.114f * nc.b;
                edgeDiffSum += std::abs(lum - nl);
            }
        }
    }

    if (count > 0) {
        b.meanLuminance     = (float)(totalLum / count);
        b.luminanceVariance = (float)((totalLumSq / count) - (b.meanLuminance * b.meanLuminance));
        b.warmness          = (float)((totalRed / count) - (totalBlue / count));
        b.texture           = (float)(edgeDiffSum / count);
    }

    cv::Mat cvMat = ofxCv::toCv(pix);
    cv::Mat gray;
    if      (cvMat.channels() == 4) cv::cvtColor(cvMat, gray, cv::COLOR_RGBA2GRAY);
    else if (cvMat.channels() == 3) cv::cvtColor(cvMat, gray, cv::COLOR_RGB2GRAY);
    else    gray = cvMat.clone();

    cv::Mat small;
    float scale = std::min(1.0f, 640.0f / w);
    cv::resize(gray, small, cv::Size((int)(w * scale), (int)(h * scale)), 0, 0, cv::INTER_AREA);

    cv::Mat edges;
    cv::Canny(small, edges, 50, 150);
    b.edgeDensity = (float)cv::countNonZero(edges) / (float)(small.rows * small.cols);

    auto orb = cv::ORB::create(500);
    std::vector<cv::KeyPoint> kpts;
    orb->detect(small, kpts);
    b.orbKeypoints = (int)kpts.size();

    ofXml out;
    out.appendChild("meanLuminance").set(b.meanLuminance);
    out.appendChild("luminanceVariance").set(b.luminanceVariance);
    out.appendChild("edgeDensity").set(b.edgeDensity);
    out.appendChild("texture").set(b.texture);
    out.appendChild("warmness").set(b.warmness);
    out.appendChild("orbKeypoints").set(b.orbKeypoints);
    out.save(xmlPath);
}

void FeatureExtractor::processVideo(Bubble& b, const string& xmlPath) {
    ofXml xml;
    if (xml.load(xmlPath)) {
        if (xml.getChild("motionEnergy") && xml.getChild("videoRhythm")) {
            b.motionEnergy = xml.getChild("motionEnergy").getFloatValue();
            b.videoRhythm  = xml.getChild("videoRhythm").getFloatValue();
            return;
        }
    }

    int totalFrames    = b.video.getTotalNumFrames();
    int framesToSample = std::min(20, totalFrames);
    int frameStep      = std::max(1, totalFrames / framesToSample);

    ofPixels lastPix;
    std::vector<double> diffs;

    for (int f = 0; f < totalFrames; f += frameStep) {
        b.video.setFrame(f);
        b.video.update();
        ofPixels curr = b.video.getPixels();
        if (!curr.isAllocated()) continue;

        if (lastPix.isAllocated() && curr.getWidth() == lastPix.getWidth()) {
            int vw = curr.getWidth(), vh = curr.getHeight();
            const int pStep = 8;
            double sum = 0; int n = 0;
            for (int y = 0; y < vh; y += pStep)
                for (int x = 0; x < vw; x += pStep) {
                    sum += std::abs(curr.getColor(x, y).getBrightness() -
                                    lastPix.getColor(x, y).getBrightness());
                    n++;
                }
            if (n > 0) diffs.push_back(sum / n);
        }
        lastPix = curr;
    }

    b.video.setFrame(0);
    b.video.play();

    if (!diffs.empty()) {
        double total = 0;
        for (double d : diffs) total += d;
        b.motionEnergy = (float)(total / diffs.size());

        double mean = b.motionEnergy;
        double varSum = 0;
        for (double d : diffs) varSum += (d - mean) * (d - mean);
        b.videoRhythm = (float)std::sqrt(varSum / diffs.size());
    }

    ofXml out;
    out.appendChild("motionEnergy").set(b.motionEnergy);
    out.appendChild("videoRhythm").set(b.videoRhythm);
    out.save(xmlPath);
}
