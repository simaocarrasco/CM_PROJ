#include "ofApp.h"
#include "FeatureExtractor.h"
#include <algorithm>
#include <cmath>

void ofApp::setup() {
	ofSetWindowTitle("Projeto CM - 3D Gallery");
	ofBackground(20, 20, 20);
	ofSetFrameRate(60);
	ofSetCircleResolution(64);

	renderer.setup();

	canvasW = ofGetWidth() * CANVAS_SCALE;
	canvasH = ofGetHeight() * CANVAS_SCALE;

	cam.setAutoDistance(false);
	cam.setPosition(canvasW * 0.5f, canvasH * 0.5f, 1500);
	cam.lookAt(glm::vec3(canvasW * 0.5f, canvasH * 0.5f, 0));
	cam.disableMouseInput();

	loadMedia();
	webcamCtrl.setup(320, 240);
}

void ofApp::loadMedia() {
	bubbles.clear();
	ofDirectory metaDir("metadata");
	if (!metaDir.exists()) metaDir.create();

	// 1. IMAGENS
	ofDirectory imgDir("multimedia");
	imgDir.allowExt("jpg");
	imgDir.allowExt("jpeg");
	imgDir.allowExt("png");
	imgDir.allowExt("gif");
	imgDir.allowExt("bmp");
	imgDir.allowExt("tga");
	imgDir.allowExt("tif");
	imgDir.allowExt("tiff");
	imgDir.listDir();

	for (int i = 0; i < (int)imgDir.size(); i++) {
		auto b = std::make_unique<Bubble>();
		string path = imgDir.getPath(i);
		if (!b->image.load(path)) continue;
		b->baseName = ofFilePath::getBaseName(path);
		b->isVideo = false;
		b->r = BUBBLE_R;
		b->x = ofRandom(b->r, canvasW - b->r);
		b->y = ofRandom(b->r, canvasH - b->r);
		b->z = 0; // Fixas na parede

		FeatureExtractor::processImage(*b, "metadata/" + b->baseName + "_meta.xml");
		bubbles.push_back(std::move(b));
	}

	// 2. VÍDEOS
	ofDirectory vidDir("multimedia");
	vidDir.allowExt("mp4");
	vidDir.allowExt("mov");
	vidDir.allowExt("avi");
	vidDir.allowExt("mkv");
	vidDir.listDir();

	for (int i = 0; i < (int)vidDir.size(); i++) {
		auto b = std::make_unique<Bubble>();
		string path = vidDir.getPath(i);
		b->baseName = ofFilePath::getBaseName(path);
		FeatureExtractor::processVideo(*b, "metadata/" + b->baseName + "_meta.xml");

		if (!b->video.load(path)) continue;
		b->video.setLoopState(OF_LOOP_NORMAL);
		b->video.play();
		b->isVideo = true;
		b->r = BUBBLE_R;
		b->x = ofRandom(b->r, canvasW - b->r);
		b->y = ofRandom(b->r, canvasH - b->r);
		b->z = 0; // Fixas na parede

		bubbles.push_back(std::move(b));
	}

	selectedIndex = bubbles.empty() ? -1 : (int)ofRandom(bubbles.size());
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

	for (auto & b : bubbles)
		b->update();
	physics.update(dt, bubbles, canvasW, canvasH);
}

void ofApp::draw() {
	cam.begin(); // LIGA A MATRIZ 3D

	// 1. Desenha SEMPRE a sala e a galeria ao fundo (z = 0)
	renderer.drawGallery(bubbles, selectedIndex, physics, canvasW, canvasH, canvasD);

	// 2. Se estiver focado, desenha o Painel de Métricas NA PAREDE 3D (z = 10)
	if (webcamCtrl.isInFocusMode()) {
		if (selectedIndex >= 0 && selectedIndex < (int)bubbles.size()) {
			renderer.drawFocusedMode3D(*bubbles[selectedIndex], canvasW, canvasH);
		}
	}

	cam.end(); // DESLIGA A MATRIZ 3D

	// Desenhamos a Interface UI e a Webcam fora do 3D (ficam no ecrã do PC)
	renderer.drawWebcam(webcamCtrl);
	reorganizeBtnRect = renderer.drawHUD(physics);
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
			Bubble & b = *bubbles[selectedIndex];
			if (b.isVideo) b.video.setPaused(!b.video.isPaused());
		}
		return;
	}

	if (reorganizeBtnRect.inside(x, y)) {
		physics.setReorganizeMode(!physics.isReorganizeMode(), bubbles, canvasW, canvasH);
		return;
	}

	for (int i = (int)bubbles.size() - 1; i >= 0; i--) {
		glm::vec3 screenPos = cam.worldToScreen(glm::vec3(bubbles[i]->x, bubbles[i]->y, bubbles[i]->z));
		float dx = x - screenPos.x;
		float dy = y - screenPos.y;
		float distToCam = std::abs(cam.getPosition().z - bubbles[i]->z);
		float scale = std::abs(cam.getPosition().z) / (distToCam > 1 ? distToCam : 1);
		float visualRadius = bubbles[i]->r * scale;

		if (dx * dx + dy * dy <= visualRadius * visualRadius) {
			selectedIndex = i;
			return;
		}
	}
}
