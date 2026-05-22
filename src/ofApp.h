#pragma once
#include "ofMain.h"
#include "ofxCv.h"

class ofApp : public ofBaseApp {
public:
	void setup();
	void update();
	void draw();

	void keyPressed(int key);
	void keyReleased(int key);
	void mousePressed(int x, int y, int button);
	void mouseDragged(int x, int y, int button);

	ofCamera cam;
	ofVec3f currentPos;
	ofVec3f camTargetPos;
	ofVec2f lastMouse;

	float heading;
	float pitch;
	float playerHeight;
	float moveSpeed;

	bool bLeft, bRight, bForward, bBackward;

	ofDirectory dir;
	vector<ofImage> images;

	vector<float> luminances;
	vector<float> edgeDensities;
	vector<int> keypoints;

	ofImage wallTexture;

	ofVideoGrabber vidGrabber;
	ofxCv::ContourFinder contourFinder;

	cv::Mat grayDiff;
	cv::Mat grayBg;

	bool bLearnBackground = true;
	int threshold = 15;
	bool showLabels;

	float imageOffsetX;
	float targetImageX; 
	float shakeIntensity;
	float shakeEndTime; 
	ofVec2f lastUserCenter;
	float lastSwipeTime;
};
