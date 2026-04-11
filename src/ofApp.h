#pragma once
#include "ofMain.h"

class ofApp : public ofBaseApp {
public:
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
