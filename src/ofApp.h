#pragma once
#include "ofMain.h"
#include "ofxCv.h"

class ofApp : public ofBaseApp {
public:

	ofVideoGrabber vidGrabber;
	ofxCv::ContourFinder contourFinder;
	cv::Mat grayDiff;
	cv::Mat grayBg;

	bool bLearnBackground = true;
	int threshold = 15;

	//This is for later, this will help if the expo is in a room and multiple people can access it.
	bool showLabels;

	ofVec3f camTargetPos;

	void setup();
	void update();
	void draw();

	ofDirectory dir;
	vector<ofImage> images;
	vector<float> luminances;
	vector<float> edgeDensities;
	vector<int> keypoints;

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
