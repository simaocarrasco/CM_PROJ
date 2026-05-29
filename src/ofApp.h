#pragma once
#include "Bubble.h"
#include "GalleryPhysics.h"
#include "GalleryRenderer.h"
#include "WebcamController.h"
#include "ofMain.h"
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

	std::vector<std::unique_ptr<Bubble>> bubbles;
	int selectedIndex = -1;

	// Virtual canvas 3D
	float canvasW = 0, canvasH = 0, canvasD = 2000;
	static constexpr float CANVAS_SCALE = 1.2f;

	// A nossa nova câmara 3D
	ofEasyCam cam;

	WebcamController webcamCtrl;
	GalleryPhysics physics;
	GalleryRenderer renderer;

	ofRectangle reorganizeBtnRect;
};
