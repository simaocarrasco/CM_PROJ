#include "WebcamController.h"
#include "ofxCv.h"
#include <cmath>

void WebcamController::setup(int w, int h) {
    camW = w; camH = h;
    webcam.setDesiredFrameRate(30);
    webcam.setup(camW, camH);
    colorImg.allocate(camW, camH);
    grayImg.allocate(camW, camH);
    prevGrayImg.allocate(camW, camH);
    faceDetector.setup("haarcascade_frontalface_default.xml");
    faceDetector.setScaleHaar(1.1f);
    faceDetector.setNeighbors(2);
}

void WebcamController::update() {
    webcam.update();
    if (!webcam.isFrameNew()) return;

    checkCoverState();

    colorImg.setFromPixels(webcam.getPixels());
    grayImg = colorImg;
    faceDetector.findHaarObjects(grayImg);

    checkFocusMode();
    checkSwipe();

    if (!faceDetector.blobs.empty()) {
        faceNormX  = faceDetector.blobs[0].centroid.x / camW - 0.5f;
        faceNormY  = faceDetector.blobs[0].centroid.y / camH - 0.5f;
        faceVisible = true;
    } else {
        faceVisible = false;
    }

    if (swipeDisplayTimer > 0.0f)
        swipeDisplayTimer -= ofGetLastFrameTime();
}

int WebcamController::consumePendingSwipe() {
    int s = pendingSwipe;
    pendingSwipe = 0;
    return s;
}

// Detects a uniform, non-black image which indicates the lens is covered by a finger.
void WebcamController::checkCoverState() {
    ofPixels& pix = webcam.getPixels();
    int w = pix.getWidth(), h = pix.getHeight();

    const int step = 12;
    float sumR = 0, sumG = 0, sumB = 0;
    int count = 0;
    for (int y = 0; y < h; y += step)
        for (int x = 0; x < w; x += step) {
            ofColor c = pix.getColor(x, y);
            sumR += c.r; sumG += c.g; sumB += c.b;
            count++;
        }
    float avgR = sumR / count, avgG = sumG / count, avgB = sumB / count;
    float avgBrightness = (avgR + avgG + avgB) / 3.0f;

    float varSum = 0;
    for (int y = 0; y < h; y += step)
        for (int x = 0; x < w; x += step) {
            ofColor c = pix.getColor(x, y);
            float dr = c.r - avgR, dg = c.g - avgG, db = c.b - avgB;
            varSum += dr*dr + dg*dg + db*db;
        }
    float variance = varSum / count;

    bool fingerDetected = (variance < 2500.0f && avgBrightness > 5.0f);

    if (fingerDetected) {
        coverFrameCount++;
        if (coverFrameCount == COVER_THRESHOLD && !covered) {
            covered = true;
            coveredTriggered = true;
        }
    } else {
        coverFrameCount = 0;
        covered = false;
    }
}

// Measures face width relative to frame to determine proximity; uses hysteresis.
void WebcamController::checkFocusMode() {
    if (faceDetector.blobs.empty()) {
        zoomInFrames = zoomOutFrames = 0;
        return;
    }

    float faceW = faceDetector.blobs[0].boundingRect.width / (float)camW;

    if (!focusedMode) {
        if (faceW > ZOOM_IN_THRESHOLD) {
            if (++zoomInFrames >= ZOOM_FRAME_THRESHOLD) {
                focusedMode  = true;
                zoomInFrames = 0;
            }
        } else {
            zoomInFrames = 0;
        }
    } else {
        if (faceW < ZOOM_OUT_THRESHOLD) {
            if (++zoomOutFrames >= ZOOM_FRAME_THRESHOLD) {
                focusedMode   = false;
                zoomOutFrames = 0;
            }
        } else {
            zoomOutFrames = 0;
        }
    }
}

// Detects a horizontal hand swipe using frame-differencing centroid tracking.
void WebcamController::checkSwipe() {
    float now = ofGetElapsedTimef();

    if (!prevGrayValid) {
        prevGrayImg   = grayImg;
        prevGrayValid = true;
        return;
    }

    IplImage* currIpl = grayImg.getCvImage();
    IplImage* prevIpl = prevGrayImg.getCvImage();
    cv::Mat curr((int)currIpl->height, (int)currIpl->width, CV_8UC1,
                 (unsigned char*)currIpl->imageData, (size_t)currIpl->widthStep);
    cv::Mat prev((int)prevIpl->height, (int)prevIpl->width, CV_8UC1,
                 (unsigned char*)prevIpl->imageData, (size_t)prevIpl->widthStep);

    cv::Mat diff, mask;
    cv::absdiff(curr, prev, diff);
    cv::threshold(diff, mask, SWIPE_DIFF_THRESH, 255, cv::THRESH_BINARY);

    cv::Moments m = cv::moments(mask, true);
    float coverage = (float)(m.m00) / (camW * camH);

    while (!swipeHistory.empty() && now - swipeHistory.front().t > SWIPE_MAX_SECS)
        swipeHistory.pop_front();

    if (coverage > SWIPE_MIN_COVERAGE && m.m00 > 0) {
        float centNormX = (float)(m.m10 / m.m00) / camW;
        swipeHistory.push_back({centNormX, now});
    }

    if (swipeHistory.size() >= 3) {
        float dx = swipeHistory.back().normX - swipeHistory.front().normX;
        if (std::abs(dx) > SWIPE_MIN_DISP) {
            swipeLabel        = (dx > 0) ? "Swipe Right ->" : "<- Swipe Left";
            swipeDisplayTimer = SWIPE_DISPLAY_DURATION;
            pendingSwipe      = (dx > 0) ? 1 : -1;
            swipeHistory.clear();
        }
    }

    prevGrayImg = grayImg;
}
