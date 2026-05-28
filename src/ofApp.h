#pragma once
#include "ofMain.h"
#include "Bubble.h"
#include "WebcamController.h"
#include "GalleryPhysics.h"
#include "GalleryRenderer.h"
#include <memory>

class ofApp : public ofBaseApp {
public:
    void setup();
    void update();
    void draw();
    void keyPressed(int key);
    void mousePressed(int x, int y, int button);

private:
    void loadMedia();
    void updateCameraPan(float dt);

    std::vector<std::unique_ptr<Bubble>> bubbles;
    int selectedIndex = -1;

    // Virtual canvas — larger than window so the camera can pan
    float canvasW = 0, canvasH = 0;
    float camX    = 0, camY    = 0;
    static constexpr float CANVAS_SCALE = 1.2f;

    // Face-driven camera pan
    static constexpr float CAM_DEAD_ZONE = 0.12f;
    static constexpr float CAM_SMOOTH    = 3.0f;

    WebcamController webcamCtrl;
    GalleryPhysics   physics;
    GalleryRenderer  renderer;

    ofRectangle reorganizeBtnRect;
};
