#include "ofApp.h"
#include "ofxCv.h"

using namespace ofxCv;
using namespace cv;

//--------------------------------------------------------------
void ofApp::setup() {
	
	ofDisableArbTex(); 
	wallTexture.load("wall_texture.jpg");
	wallTexture.getTexture().setTextureWrap(GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);

	ofSetVerticalSync(true);
	ofEnableDepthTest();

	playerHeight = 0; 
	moveSpeed = 10.0f;
	heading = 0;
	pitch = 0;

	bLeft = bRight = bForward = bBackward = false;

	cam.setPosition(0, playerHeight, 500);
	camTargetPos.set(0, 0, 500);

	dir.listDir("paintings/"); 
	dir.allowExt("jpg");
	dir.allowExt("png");
	dir.sort();

	if (dir.size() > 0) {
		images.assign(dir.size(), ofImage());
		luminances.assign(dir.size(), 0.0f);
		edgeDensities.assign(dir.size(), 0.0f);
		keypoints.assign(dir.size(), 0);

		//Para cada imagem soma a luminancia dos seus pixeis e faz a média
		for (int i = 0; i < (int)dir.size(); i++) {
			images[i].load(dir.getPath(i));
			ofPixels pixels = images[i].getPixels();
			float total = 0;
			for (size_t p = 0; p < pixels.size(); p++) {
				total += pixels.getColor(p).getBrightness();
			}
			luminances[i] = total / pixels.size();

			// Preparação de imagem para processamento moderno
			ofPixels rgbPixels = pixels;
			if (rgbPixels.getNumChannels() != 3) {
				rgbPixels.setImageType(OF_IMAGE_COLOR);
			}

			Mat mat = toCv(rgbPixels);
			Mat gray;
			cvtColor(mat, gray, COLOR_RGB2GRAY);

			// 2. Densidade de Arestas (Edge Density)
			Mat edges;
			Canny(gray, edges, 50, 150);
			float edgeCount = countNonZero(edges);
			edgeDensities[i] = edgeCount / (rgbPixels.getWidth() * rgbPixels.getHeight());

			// 3. Keypoints (Cantos Detetados)
			vector<Point2f> corners;
			goodFeaturesToTrack(gray, corners, 100, 0.01, 10);
			keypoints[i] = corners.size();
		}
	}

	//Gets a video of 320x240 p
	vidGrabber.setup(320, 240);

	//This is for noise reduction and colour sensitivity
    contourFinder.setMinAreaRadius(20);
    contourFinder.setMaxAreaRadius(200);
    contourFinder.setThreshold(15);

	//This just stors the trace of the obj for 15 frames, and defines that quick movements are not recorded
    contourFinder.getTracker().setPersistence(15);
    contourFinder.getTracker().setMaximumDistance(32);

    showLabels = true;
}

//--------------------------------------------------------------
void ofApp::update() {
	ofVec3f lookDir;
	lookDir.x = sin(ofDegToRad(heading)) * cos(ofDegToRad(pitch));
	lookDir.y = sin(ofDegToRad(pitch));
	lookDir.z = -cos(ofDegToRad(heading)) * cos(ofDegToRad(pitch));
	cam.lookAt(cam.getPosition() + lookDir);

	
	ofVec3f walkDir;
	walkDir.x = sin(ofDegToRad(heading));
	walkDir.z = -cos(ofDegToRad(heading));
	walkDir.y = 0; // Strictly horizontal movement

	ofVec3f sideDir = walkDir.getCrossed(ofVec3f(0, 1, 0)); 

	ofVec3f pos = cam.getPosition();

	if (bForward) pos += walkDir * moveSpeed;
	if (bBackward) pos -= walkDir * moveSpeed;
	if (bLeft) pos -= sideDir * moveSpeed;
	if (bRight) pos += sideDir * moveSpeed;

	
	pos.y = playerHeight;

	cam.setPosition(pos);
	/**
	//Captures the image
	vidGrabber.update();
	//only if it is a frame we start calculations
	if (vidGrabber.isFrameNew()) {

		//Converts the video into a cv type and translates it to grayscale
		Mat currentFrame = toCv(vidGrabber.getPixels());
		Mat gray;
		cvtColor(currentFrame, gray, COLOR_RGB2GRAY);



		if (bLearnBackground) {
			gray.copyTo(grayBg);
			bLearnBackground = false;
		}

		absdiff(grayBg, gray, grayDiff);

		//Just clean the grayscale image
		ofxCv::threshold(grayDiff, threshold);
		erode(grayDiff, grayDiff, Mat());
		dilate(grayDiff, grayDiff, Mat());
		ofxCv::blur(grayDiff, 10);

		contourFinder.findContours(grayDiff);

		//If there is an object on screen it will map it into the world
		if (contourFinder.size() > 0) {
			ofVec2f center = toOf(contourFinder.getCenter(0));
			float area = contourFinder.getContourArea(0);

			camTargetPos.x = ofMap(center.x, 0, vidGrabber.getWidth(), 1000, -1000, true);
			camTargetPos.z = ofMap(area, 2000, 25000, 900, 150, true);
		}
	}**/

	ofVec3f currentPos = cam.getPosition();
	float smoothing = 0.08f;

	//make the position updates
	currentPos.x += (camTargetPos.x - currentPos.x) * smoothing;
	currentPos.z += (camTargetPos.z - currentPos.z) * smoothing;
	currentPos.y = 0;

	cam.setPosition(currentPos);
}

//--------------------------------------------------------------
void ofApp::draw() {
	ofBackground(20);
	cam.begin();

	
	float w = 2500.0f;
	float h = 800.0f;
	float d = 2000.0f;

	float hw = w / 2.0f;
	float hh = h / 2.0f;
	float hd = d / 2.0f;


	// --- 1. FLOOR (Solid) ---
	ofSetColor(50, 50, 50);
	ofPushMatrix();
	ofTranslate(0, -hh, 0);
	ofRotateDeg(-90, 1, 0, 0);
	ofDrawRectangle(-hw, -hd, w, d);
	ofPopMatrix();

	// --- 2. CEILING (Solid) ---
	ofSetColor(180, 180, 180);
	ofPushMatrix();
	ofTranslate(0, hh, 0);
	ofRotateDeg(90, 1, 0, 0);
	ofDrawRectangle(-hw, -hd, w, d);
	ofPopMatrix();

	// --- WALL RENDERING START ---
	ofSetColor(0,0,0); 

	// --- 3. BACK WALL ---
	ofPushMatrix();
	ofTranslate(0, 0, -hd);
	ofDrawPlane(0, 0, w, h); 
	ofPopMatrix();

	ofSetColor(255);
	wallTexture.getTexture().bind();

	// --- 4. FRONT WALL ---
	ofPushMatrix();
	ofTranslate(0, 0, hd);
	ofRotateDeg(180, 0, 1, 0);
	ofDrawPlane(0, 0, w, h);
	ofPopMatrix();

	// --- 5. LEFT WALL ---
	ofPushMatrix();
	ofTranslate(-hw, 0, 0);
	ofRotateDeg(90, 0, 1, 0);
	ofDrawPlane(0, 0, d, h); 
	ofPopMatrix();

	// --- 6. RIGHT WALL ---
	ofPushMatrix();
	ofTranslate(hw, 0, 0);
	ofRotateDeg(-90, 0, 1, 0);
	ofDrawPlane(0, 0, d, h);
	ofPopMatrix();

	wallTexture.getTexture().unbind();
	// --- WALL RENDERING END ---

	// --- DRAW PAINTINGS ---
	ofSetColor(255);
	float offset = 4.0f; // Shift painting slightly away from wall to avoid flickering

	// Novas dimensões para o ecrã e imagem
	float frameWidth = 2200.0f; // Quase a largura da parede
	float frameHeight = 600.0f; // Altura do ecrã
	float imgHeight = 450.0f; // Altura da imagem

	if (images.size() >= 1) {
		// Painting 1: Back Wall
		ofPushMatrix();
		ofTranslate(0, 0, -hd + offset);
		ofSetColor(255);
		images[1].draw(-150, -150, 300, 300);
		string metricText = "Luminancia: " + ofToString(luminances[0], 1) + " | Edges: " + ofToString(edgeDensities[0], 3) +
			" | Keypoints: " + ofToString(keypoints[0]);
		float textWidth = metricText.length() * 8;
		ofDrawBitmapString(metricText, 0, frameHeight / 2 -20);
		ofPopMatrix();
	}

	if (images.size() >= 2) {
		// Painting 2: Front Wall
		ofPushMatrix();
        ofTranslate(0, 0, hd - offset);
        ofRotateDeg(180, 0, 1, 0);
        
        ofSetColor(40, 40, 40);
        ofDrawRectangle(-160, -160, 320, 350);
        
        ofSetColor(255);
        images[1].draw(-150, -150, 300, 300);

        string metricText = "Luminancia: " + ofToString(luminances[1], 1);
        ofDrawBitmapString(metricText, -140, 165);

        ofPopMatrix();
	}

	if (images.size() >= 3) {
		// Painting 3: Left Wall
		ofPushMatrix();
		ofTranslate(-hw + offset, 0, 0);
		ofRotateDeg(90, 0, 1, 0);
		images[2].draw(-150, -150, 300, 300);
		ofPopMatrix();
	}

	if (images.size() >= 4) {
		// Painting 4: Right Wall
		ofPushMatrix();
		ofTranslate(hw - offset, 0, 0);
		ofRotateDeg(-90, 0, 1, 0);
		images[3].draw(-150, -150, 300, 300);
		ofPopMatrix();
	}

	cam.end();

	ofSetColor(255);
	if (!grayDiff.empty()) {
		ofxCv::drawMat(grayDiff, 20, 20);
	}
	//contourFinder.draw();
}


// --- Input Handling ---

void ofApp::keyPressed(int key) {
	if (key == 'w' || key == 'W') bForward = true;
	if (key == 's' || key == 'S') bBackward = true;
	if (key == 'a' || key == 'A') bLeft = true;
	if (key == 'd' || key == 'D') bRight = true;


	//This is to reset the reference of OpenCV
	if (key == ' ') { 
		bLearnBackground = true; 
	}
}

void ofApp::keyReleased(int key) {
	if (key == 'w' || key == 'W') bForward = false;
	if (key == 's' || key == 'S') bBackward = false;
	if (key == 'a' || key == 'A') bLeft = false;
	if (key == 'd' || key == 'D') bRight = false;
}

void ofApp::mousePressed(int x, int y, int button) {
	if (button == OF_MOUSE_BUTTON_LEFT) {
		lastMouse.set(x, y);
	}
}

void ofApp::mouseDragged(int x, int y, int button) {
	if (button == OF_MOUSE_BUTTON_LEFT) {
		ofVec2f mouseDiff = ofVec2f(x, y) - lastMouse;
		float sensitivity = 0.2f;
		heading += mouseDiff.x * sensitivity;
		pitch -= mouseDiff.y * sensitivity;
		pitch = ofClamp(pitch, -89.0f, 89.0f);
		lastMouse.set(x, y);
	}
}
