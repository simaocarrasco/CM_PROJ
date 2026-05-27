#pragma once
#include "ofMain.h"
#include "ofxCvHaarFinder.h"
#include "ofxCvColorImage.h"
#include "ofxCvGrayscaleImage.h"
#include "ofxCv.h"
#include <memory>

static const int BUBBLE_R  = 90;
static const int FBO_SIZE  = BUBBLE_R * 2 + 4;

struct Bubble {
    float x = 0, y = 0;
    float vx = 0, vy = 0;
    float r = BUBBLE_R;
    float shuffleDirX = 0, shuffleDirY = 0;
    bool isVideo = false;
    ofImage       image;
    ofVideoPlayer video;
    string baseName;

    // image metadata
    float meanLuminance    = 0;
    float luminanceVariance= 0;
    float edgeDensity      = 0;
    float texture          = 0;
    float warmness         = 0;
    int   orbKeypoints     = 0;

    // video metadata
    float motionEnergy = 0;
    float videoRhythm  = 0;

    float mediaW() const { return isVideo ? video.getWidth()  : image.getWidth(); }
    float mediaH() const { return isVideo ? video.getHeight() : image.getHeight(); }
    void update()        { if (isVideo) video.update(); }
    void drawMedia(float px, float py, float pw, float ph) {
        if (isVideo) video.draw(px, py, pw, ph);
        else         image.draw(px, py, pw, ph);
    }
};

class ofApp : public ofBaseApp {
public:
    void setup();
    void update();
    void draw();
    void keyPressed(int key);
    void mousePressed(int x, int y, int button);

private:
    void loadMedia();
    void updatePhysics(float dt);
    void applyShuffleForces(float dt);
    void drawBubble(Bubble& b, bool selected);
    void drawFocusedMode();
    void drawWebcam();
    void checkCoverState();
    void checkFocusMode();
    void triggerShuffle();

    std::vector<std::unique_ptr<Bubble>> bubbles;
    int   selectedIndex = -1;
    ofFbo bubbleFbo;

    // Virtual canvas — larger than the window so the camera can pan
    float canvasW = 0, canvasH = 0;
    float camX    = 0, camY    = 0;
    static constexpr float CANVAS_SCALE = 1.2f; // canvas is 1.2× the window size

    // Face-driven camera pan
    float faceNormX  = 0, faceNormY  = 0;
    bool  faceVisible = false;
    static constexpr float CAM_DEAD_ZONE = 0.12f; // face movement ignored inside this radius
    static constexpr float CAM_SMOOTH    = 3.0f;  // camera lerp speed (higher = snappier)

    // Webcam + face detection
    ofVideoGrabber      webcam;
    int                 camW = 320, camH = 240;
    ofxCvColorImage     colorImg;
    ofxCvGrayscaleImage grayImg;
    ofxCvHaarFinder     faceDetector;
    int dispW = 320, dispH = 240, margin = 10;

    // Focus mode (face close to webcam → fullscreen selected media)
    bool focusedMode    = false;
    int  zoomInFrames   = 0;
    int  zoomOutFrames  = 0;
    static const int   ZOOM_FRAME_THRESHOLD  = 15;   // consecutive frames to switch
    static constexpr float ZOOM_IN_THRESHOLD  = 0.50f; // face width / camW to enter focus
    static constexpr float ZOOM_OUT_THRESHOLD = 0.30f; // face width / camW to exit focus

    // Cover detection
    bool isCovered       = false;
    int  coverFrameCount = 0;
    static const int COVER_THRESHOLD = 10; // consecutive frames needed

    // Shuffle
    bool  shuffleActive = false;
    float shuffleTimer  = 0.0f;
    static constexpr float SHUFFLE_DURATION = 3.0f;  // seconds of sustained movement
    static constexpr float SHUFFLE_SPEED    = 150.0f; // target speed during shuffle (px/s)
    static constexpr float SHUFFLE_STEER    = 4.0f;   // how quickly bubble returns to its direction after a collision
};
