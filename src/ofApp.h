#pragma once
#include "ofMain.h"
#include "ofxOpenCv.h"

class ofApp : public ofBaseApp {
public:

	ofVideoGrabber vidGrabber;
	ofxCvColorImage colorImg;//The RGB colors of cam recording
	ofxCvGrayscaleImage grayImage;//The grayscale translation of colorImg
	ofxCvGrayscaleImage grayBg;//Reference for Opencv calculations
	ofxCvGrayscaleImage grayDiff;//The difference between frames
	ofxCvContourFinder contourFinder;

	bool bLearnBackground = true; // Para "limpar" o fundo
	int threshold = 30; // Sensibilidade ao movimento

	ofVec3f camTargetPos;

	void setup();
	void update();
	void draw();

	ofDirectory dir;
	vector<ofImage> images;

	void mouseDragged(int x, int y, int button);
	void mousePressed(int x, int y, int button);
	void keyPressed(int key);
	void keyReleased(int key);

	ofCamera cam;
	ofVec2f lastMouse;
	float heading;
	float pitch;

	ofImage wallTexture;

	float playerHeight;
	float moveSpeed;

	
	bool bLeft, bRight, bForward, bBackward;
};
