#pragma once
#include "ofMain.h"
#include "ofxCvHaarFinder.h"
#include "ofxCvColorImage.h"
#include "ofxCvGrayscaleImage.h"
#include <deque>

// Manages webcam capture, face tracking, cover detection, and swipe gesture recognition.
class WebcamController {
public:
    void setup(int w, int h);
    void update();

    // Face state
    bool  isFaceVisible() const { return faceVisible;  }
    float getFaceNormX()  const { return faceNormX;    }
    float getFaceNormY()  const { return faceNormY;    }

    // Focus mode: face close to camera triggers fullscreen view
    bool  isInFocusMode() const { return focusedMode;  }

    // Cover trigger: fires once each time the lens is covered; caller must clear it
    bool  wasCovered()          const { return coveredTriggered; }
    void  clearCoveredTrigger()       { coveredTriggered = false; }

    // Swipe: returns +1 (right), -1 (left), or 0; clears the pending value
    int   consumePendingSwipe();

    // Swipe label for the renderer
    const string& getSwipeLabel() const { return swipeLabel;       }
    float         getSwipeTimer() const { return swipeDisplayTimer; }

    // Raw access needed by GalleryRenderer
    ofVideoGrabber&  getWebcam()       { return webcam;       }
    ofxCvHaarFinder& getFaceDetector() { return faceDetector; }
    int getWidth()  const { return camW; }
    int getHeight() const { return camH; }

private:
    void checkCoverState();
    void checkFocusMode();
    void checkSwipe();

    ofVideoGrabber      webcam;
    int                 camW = 320, camH = 240;
    ofxCvColorImage     colorImg;
    ofxCvGrayscaleImage grayImg, prevGrayImg;
    ofxCvHaarFinder     faceDetector;

    float faceNormX     = 0, faceNormY = 0;
    bool  faceVisible   = false;

    bool  focusedMode   = false;
    int   zoomInFrames  = 0, zoomOutFrames = 0;

    bool  covered           = false;
    bool  coveredTriggered  = false;
    int   coverFrameCount   = 0;

    bool  prevGrayValid      = false;
    int   pendingSwipe       = 0;
    string swipeLabel;
    float  swipeDisplayTimer = 0.0f;

    struct MotionSample { float normX; float t; };
    std::deque<MotionSample> swipeHistory;

    static constexpr float ZOOM_IN_THRESHOLD  = 0.50f;
    static constexpr float ZOOM_OUT_THRESHOLD = 0.30f;
    static const int       ZOOM_FRAME_THRESHOLD = 15;
    static const int       COVER_THRESHOLD      = 10;
    static constexpr float SWIPE_MIN_COVERAGE   = 0.03f;
    static constexpr float SWIPE_MIN_DISP       = 0.38f;
    static constexpr float SWIPE_MAX_SECS       = 0.45f;
    static constexpr int   SWIPE_DIFF_THRESH    = 30;

public:
    static constexpr float SWIPE_DISPLAY_DURATION = 1.5f;
};
