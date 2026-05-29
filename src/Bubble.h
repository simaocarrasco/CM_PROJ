#pragma once
#include "ofMain.h"

// Reduzi ligeiramente o raio para haver mais espaço no 3D
static const int BUBBLE_R = 75;
static const int FBO_SIZE = BUBBLE_R * 2 + 4;

struct Bubble {
	float x = 0, y = 0, z = 0; // Eixo Z adicionado
	float vx = 0, vy = 0, vz = 0; // Velocidade do eixo Z
	float r = BUBBLE_R;
	bool isVideo = false;
	ofImage image;
	ofVideoPlayer video;
	string baseName;

	// Image descriptors
	float meanLuminance = 0;
	float luminanceVariance = 0;
	float edgeDensity = 0;
	float texture = 0;
	float warmness = 0;
	int orbKeypoints = 0;

	// Video descriptors
	float motionEnergy = 0;
	float videoRhythm = 0;

	// Target position during reorganize mode
	float reorgTargetX = 0, reorgTargetY = 0, reorgTargetZ = 0;

	float mediaW() const { return isVideo ? video.getWidth() : image.getWidth(); }
	float mediaH() const { return isVideo ? video.getHeight() : image.getHeight(); }
	void update() {
		if (isVideo) video.update();
	}
	void drawMedia(float px, float py, float pw, float ph) {
		if (isVideo)
			video.draw(px, py, pw, ph);
		else
			image.draw(px, py, pw, ph);
	}
};
