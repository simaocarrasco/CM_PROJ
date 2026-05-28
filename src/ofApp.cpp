#include "ofApp.h"
#include "FeatureExtractor.h"
#include <algorithm>
#include <cmath>

void ofApp::setup() {
    ofSetWindowTitle("Projeto CM");
    ofBackground(20, 20, 20);
    ofSetFrameRate(60);
    ofSetCircleResolution(64);

    webcamCtrl.setup(320, 240);
    renderer.setup();

    canvasW = ofGetWidth()  * CANVAS_SCALE;
    canvasH = ofGetHeight() * CANVAS_SCALE;
    camX    = (canvasW - ofGetWidth())  * 0.5f;
    camY    = (canvasH - ofGetHeight()) * 0.5f;

    loadMedia();
}

void ofApp::loadMedia() {
    bubbles.clear();

    ofDirectory metaDir("metadata");
    if (!metaDir.exists()) metaDir.create();

    ofDirectory imgDir("multimedia");
    imgDir.allowExt("jpg");  imgDir.allowExt("jpeg");
    imgDir.allowExt("png");  imgDir.allowExt("gif");
    imgDir.allowExt("bmp");  imgDir.allowExt("tga");
    imgDir.allowExt("tif");  imgDir.allowExt("tiff");
    imgDir.listDir();

    for (int i = 0; i < (int)imgDir.size(); i++) {
        auto b = std::make_unique<Bubble>();
        string path = imgDir.getPath(i);
        if (!b->image.load(path)) continue;
        b->baseName = ofFilePath::getBaseName(path);
        b->isVideo  = false;
        b->r        = BUBBLE_R;
        b->x        = ofRandom(b->r, canvasW - b->r);
        b->y        = ofRandom(b->r, canvasH - b->r);
        FeatureExtractor::processImage(*b, "metadata/" + b->baseName + "_meta.xml");
        bubbles.push_back(std::move(b));
    }

    ofDirectory vidDir("multimedia");
    vidDir.allowExt("mp4"); vidDir.allowExt("mov");
    vidDir.allowExt("avi"); vidDir.allowExt("mkv");
    vidDir.listDir();

    for (int i = 0; i < (int)vidDir.size(); i++) {
        auto b = std::make_unique<Bubble>();
        string path = vidDir.getPath(i);
        if (!b->video.load(path)) continue;
        b->baseName = ofFilePath::getBaseName(path);
        b->video.setLoopState(OF_LOOP_NORMAL);
        b->video.play();
        b->isVideo = true;
        b->r       = BUBBLE_R;
        b->x       = ofRandom(b->r, canvasW - b->r);
        b->y       = ofRandom(b->r, canvasH - b->r);
        FeatureExtractor::processVideo(*b, "metadata/" + b->baseName + "_meta.xml");
        bubbles.push_back(std::move(b));
    }

    selectedIndex = bubbles.empty() ? -1 : (int)ofRandom(bubbles.size());
}

// Pans the virtual camera based on face position; dead zone prevents jitter.
void ofApp::updateCameraPan(float dt) {
    if (!webcamCtrl.isFaceVisible()) return;

    float maxCamX = canvasW - ofGetWidth();
    float maxCamY = canvasH - ofGetHeight();

    auto applyDead = [&](float norm) -> float {
        float a = std::abs(norm);
        if (a <= CAM_DEAD_ZONE) return 0.0f;
        float eff = (a - CAM_DEAD_ZONE) / (0.5f - CAM_DEAD_ZONE);
        return ofClamp(eff, 0.0f, 1.0f) * (norm > 0 ? 1.0f : -1.0f);
    };

    float targetX = maxCamX * 0.5f - applyDead(webcamCtrl.getFaceNormX()) * maxCamX * 0.5f;
    float targetY = maxCamY * 0.5f - applyDead(webcamCtrl.getFaceNormY()) * maxCamY * 0.5f;

    float alpha = 1.0f - std::exp(-CAM_SMOOTH * dt);
    camX += (targetX - camX) * alpha;
    camY += (targetY - camY) * alpha;
}

void ofApp::update() {
    float dt = ofGetLastFrameTime();

    webcamCtrl.update();

    if (webcamCtrl.wasCovered()) {
        webcamCtrl.clearCoveredTrigger();
        if (!physics.isReorganizeMode())
            physics.triggerHotCold(bubbles);
    }

    int swipe = webcamCtrl.consumePendingSwipe();
    if (swipe != 0 && physics.isReorganizeMode())
        physics.cycleReorgParam(swipe, bubbles, canvasW, canvasH);

    updateCameraPan(dt);

    for (auto& b : bubbles) b->update();
    physics.update(dt, bubbles, canvasW, canvasH);
}

void ofApp::draw() {
    if (webcamCtrl.isInFocusMode()) {
        if (selectedIndex >= 0 && selectedIndex < (int)bubbles.size())
            renderer.drawFocusedMode(*bubbles[selectedIndex]);
    } else {
        renderer.drawGallery(bubbles, selectedIndex, camX, camY, physics);
        renderer.drawWebcam(webcamCtrl);
        reorganizeBtnRect = renderer.drawHUD(physics);
    }

    renderer.drawHotColdPopup(physics.getHotColdText(), physics.getHotColdTimer());
    renderer.drawSwipeLabel(webcamCtrl.getSwipeLabel(), webcamCtrl.getSwipeTimer());
}

void ofApp::keyPressed(int key) {
    if (key == 'r' || key == 'R') loadMedia();
    if (key == OF_KEY_F11 || key == 'f') ofToggleFullscreen();
}

void ofApp::mousePressed(int x, int y, int button) {
    if (webcamCtrl.isInFocusMode()) {
        if (selectedIndex >= 0 && selectedIndex < (int)bubbles.size()) {
            Bubble& b = *bubbles[selectedIndex];
            if (b.isVideo) b.video.setPaused(!b.video.isPaused());
        }
        return;
    }

    if (reorganizeBtnRect.inside(x, y)) {
        physics.setReorganizeMode(!physics.isReorganizeMode(), bubbles, canvasW, canvasH);
        return;
    }

    float cx = x + camX;
    float cy = y + camY;
    for (int i = (int)bubbles.size() - 1; i >= 0; i--) {
        float dx = cx - bubbles[i]->x;
        float dy = cy - bubbles[i]->y;
        if (dx*dx + dy*dy <= bubbles[i]->r * bubbles[i]->r) {
            selectedIndex = i;
            return;
        }
    }
}
