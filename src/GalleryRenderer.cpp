#include "GalleryRenderer.h"
#include "GalleryPhysics.h"
#include "WebcamController.h"
#include "FeatureExtractor.h"
#include <cmath>
#include <algorithm>

void GalleryRenderer::setup() {
    ofFbo::Settings s;
    s.width          = FBO_SIZE;
    s.height         = FBO_SIZE;
    s.internalformat = GL_RGBA;
    s.useDepth       = false;
    s.useStencil     = true;
    bubbleFbo.allocate(s);
}

// Renders a single bubble clipped to a circle using the stencil buffer.
void GalleryRenderer::drawBubble(Bubble& b, bool selected) {
    float cx = FBO_SIZE * 0.5f;

    bubbleFbo.begin();
    ofClear(0, 0, 0, 0);
    glClear(GL_STENCIL_BUFFER_BIT);

    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    ofFill();
    ofSetColor(255);
    ofDrawCircle(cx, cx, b.r);

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilFunc(GL_EQUAL, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    ofDisableAlphaBlending();

    float mw = b.mediaW(), mh = b.mediaH();
    if (mw > 0 && mh > 0) {
        float diam  = b.r * 2.0f;
        float scale = std::max(diam / mw, diam / mh);
        float dw    = mw * scale;
        float dh    = mh * scale;
        ofSetColor(255);
        b.drawMedia(cx - dw * 0.5f, cx - dh * 0.5f, dw, dh);
    }

    glDisable(GL_STENCIL_TEST);
    ofEnableAlphaBlending();
    bubbleFbo.end();

    ofSetColor(255);
    bubbleFbo.draw(b.x - cx, b.y - cx);

    ofNoFill();
    if (selected) {
        float t     = ofGetElapsedTimef();
        float hue   = fmod(t * 50.0f, 255.0f);
        float pulse = 0.6f + 0.4f * sinf(t * 4.0f);
        ofColor gc  = ofColor::fromHsb((unsigned char)hue, 220, 255);

        ofSetColor(gc.r, gc.g, gc.b, (int)(120 * pulse));
        ofSetLineWidth(6);
        ofDrawCircle(b.x, b.y, b.r + 5);

        ofSetColor(gc.r, gc.g, gc.b, 255);
        ofSetLineWidth(2.5f);
        ofDrawCircle(b.x, b.y, b.r + 1);
    } else {
        ofSetColor(255, 255, 255, 160);
        ofSetLineWidth(2);
        ofDrawCircle(b.x, b.y, b.r);
    }
    ofFill();
    ofSetLineWidth(1);
}

void GalleryRenderer::drawReorganizePoles(const GalleryPhysics& physics) {
    int idx = physics.getReorgParamIdx();

    ofNoFill();
    ofSetLineWidth(2);
    ofSetColor(100, 150, 255, 60);
    ofDrawCircle(physics.getPoleLowX(), physics.getPoleLowY(), 140);
    ofFill();
    ofSetColor(100, 150, 255, 200);
    ofDrawCircle(physics.getPoleLowX(), physics.getPoleLowY(), 8);
    ofSetColor(100, 150, 255, 200);
    ofDrawBitmapString(string("Low ") + FeatureExtractor::FEATURE_NAMES[idx],
                       physics.getPoleLowX() - 40, physics.getPoleLowY() + 165);

    ofNoFill();
    ofSetColor(255, 140, 80, 60);
    ofDrawCircle(physics.getPoleHighX(), physics.getPoleHighY(), 140);
    ofFill();
    ofSetColor(255, 140, 80, 200);
    ofDrawCircle(physics.getPoleHighX(), physics.getPoleHighY(), 8);
    ofSetColor(255, 140, 80, 200);
    ofDrawBitmapString(string("High ") + FeatureExtractor::FEATURE_NAMES[idx],
                       physics.getPoleHighX() - 40, physics.getPoleHighY() + 165);

    ofSetLineWidth(1);
    ofFill();
}

void GalleryRenderer::drawGallery(const std::vector<std::unique_ptr<Bubble>>& bubbles,
                                   int selectedIdx, float camX, float camY,
                                   const GalleryPhysics& physics) {
    ofBackground(20, 20, 20);
    ofPushMatrix();
    ofTranslate(-camX, -camY);

    if (physics.isReorganizeMode())
        drawReorganizePoles(physics);

    for (int i = 0; i < (int)bubbles.size(); i++)
        drawBubble(*bubbles[i], i == selectedIdx);

    ofPopMatrix();
}

void GalleryRenderer::drawFocusedMode(Bubble& b) {
    ofBackground(10, 10, 10);
    float mw = b.mediaW(), mh = b.mediaH();
    if (mw <= 0 || mh <= 0) return;

    float winW = (float)ofGetWidth();
    float winH = (float)ofGetHeight();

    float panelWidth    = winW * 0.35f;
    float mediaDisplayW = winW - panelWidth;
    float scale = std::min(mediaDisplayW / mw, winH / mh);
    float dw    = mw * scale, dh = mh * scale;
    float mediaX = (mediaDisplayW - dw) * 0.5f;
    float mediaY = (winH - dh) * 0.5f;

    ofSetColor(255);
    b.drawMedia(mediaX, mediaY, dw, dh);

    float panelX = mediaDisplayW;
    ofSetColor(25, 25, 25);
    ofDrawRectangle(panelX, 0, panelWidth, winH);
    ofSetColor(40, 40, 40);
    ofSetLineWidth(2);
    ofDrawLine(panelX, 0, panelX, winH);
    ofSetLineWidth(1);

    float textX = panelX + 40;
    float textY = 90;

    auto drawLabel = [&](const string& label, const string& val) {
        ofSetColor(255);
        ofDrawBitmapString(label, textX, textY);
        ofSetColor(180, 180, 180);
        ofDrawBitmapString(val, textX, textY + 18);
        textY += 38;
    };

    if (!b.isVideo) {
        drawLabel("Mean Luminance:",     ofToString(b.meanLuminance, 1) + " / 255");
        drawLabel("Luminance Variance:", ofToString(b.luminanceVariance, 1));
        drawLabel("Edge Density:",       ofToString(b.edgeDensity * 100.0f, 1) + "%");
        drawLabel("Texture:",            ofToString(b.texture, 2));
        drawLabel("Warmness:",           (b.warmness >= 0 ? "Warm " : "Cool ") + ofToString(b.warmness, 1));
        drawLabel("ORB Keypoints:",      ofToString(b.orbKeypoints));
    } else {
        drawLabel("Motion Energy:",      ofToString(b.motionEnergy, 2));
        drawLabel("Video Rhythm:",       ofToString(b.videoRhythm, 2));
    }
}

void GalleryRenderer::drawWebcam(WebcamController& input) {
    const int dispW = 320, dispH = 240, margin = 10;
    int x = margin;
    int y = ofGetHeight() - dispH - margin;

    ofSetColor(0);
    ofDrawRectangle(x - 2, y - 2, dispW + 4, dispH + 4);
    ofSetColor(255);
    input.getWebcam().draw(x, y, dispW, dispH);

    auto& blobs = input.getFaceDetector().blobs;
    if (!blobs.empty()) {
        float sx = (float)dispW / input.getWidth();
        float sy = (float)dispH / input.getHeight();
        ofNoFill();
        ofSetColor(0, 220, 80);
        ofSetLineWidth(2);
        for (auto& blob : blobs) {
            ofDrawRectangle(
                x + blob.boundingRect.x * sx,
                y + blob.boundingRect.y * sy,
                blob.boundingRect.width  * sx,
                blob.boundingRect.height * sy
            );
        }
        ofFill();
        ofSetLineWidth(1);
    }
}

ofRectangle GalleryRenderer::drawHUD(const GalleryPhysics& physics) {
    float bx = ofGetWidth() - 175.0f, by = 15.0f, bw = 165.0f, bh = 36.0f;
    ofRectangle btnRect(bx, by, bw, bh);

    ofSetColor(physics.isReorganizeMode() ? ofColor(190, 50, 50) : ofColor(50, 160, 70));
    ofDrawRectangle(btnRect);
    ofSetColor(255);
    ofDrawBitmapString(physics.isReorganizeMode() ? "EXIT REORGANIZE" : "  REORGANIZE",
                       bx + 8, by + 24);

    if (physics.isReorganizeMode()) {
        float winW = ofGetWidth();
        ofSetColor(0, 0, 0, 140);
        ofDrawRectangle(0, 58, winW, 38);

        string hud = string("Sorting by: ") + FeatureExtractor::FEATURE_NAMES[physics.getReorgParamIdx()]
                     + "    [swipe left / right to change]";
        ofSetColor(255, 220, 80);
        ofDrawBitmapString(hud, 14, 82);

        if (physics.getReorgTimer() > 0.0f) {
            float prog = physics.getReorgTimer() / GalleryPhysics::REORG_DURATION;
            ofSetColor(255, 220, 80, 50);
            ofDrawRectangle(0, 96, winW * prog, 4);
        }
    }

    return btnRect;
}

void GalleryRenderer::drawSwipeLabel(const string& label, float timer) {
    if (timer <= 0.0f) return;

    float alpha = ofClamp(timer / SWIPE_DISPLAY_DURATION, 0.0f, 1.0f);
    float winW  = (float)ofGetWidth();
    float winH  = (float)ofGetHeight();
    float scale = 3.0f;
    float charW = 8.0f * scale;
    float charH = 13.0f * scale;
    float textW = (float)label.size() * charW;

    ofSetColor(0, 0, 0, (int)(160 * alpha));
    ofDrawRectangle(0, winH * 0.42f, winW, charH + 40);

    ofPushMatrix();
    ofTranslate((winW - textW) * 0.5f, winH * 0.42f + charH + 10);
    ofScale(scale, scale);
    ofSetColor(255, 220, 50, (int)(255 * alpha));
    ofDrawBitmapString(label, 0, 0);
    ofPopMatrix();

    ofSetColor(255);
}

void GalleryRenderer::drawHotColdPopup(const string& text, float timer) {
    if (timer <= 0.0f) return;

    float alpha = ofClamp(timer / HOTCOLD_POPUP_DURATION, 0.0f, 1.0f);
    float winW  = ofGetWidth();
    ofSetColor(0, 0, 0, (int)(170 * alpha));
    ofDrawRectangle(0, 12, winW, 40);
    ofSetColor(255, 200, 80, (int)(255 * alpha));
    ofDrawBitmapString(text, winW * 0.5f - text.size() * 4, 38);
    ofSetColor(255);
}
