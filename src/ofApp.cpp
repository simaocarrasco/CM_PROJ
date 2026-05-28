#include "ofApp.h"
#include <algorithm>
#include <cmath>

void ofApp::setup() {
    ofSetWindowTitle("Projeto CM");
    ofBackground(20, 20, 20);
    ofSetFrameRate(60);
    ofSetCircleResolution(64);

    webcam.setDesiredFrameRate(30);
    webcam.setup(camW, camH);

    colorImg.allocate(camW, camH);
    grayImg.allocate(camW, camH);
    faceDetector.setup("haarcascade_frontalface_default.xml");
    faceDetector.setScaleHaar(1.1f);
    faceDetector.setNeighbors(2);

    ofFbo::Settings fboSettings;
    fboSettings.width          = FBO_SIZE;
    fboSettings.height         = FBO_SIZE;
    fboSettings.internalformat = GL_RGBA;
    fboSettings.useDepth       = false;
    fboSettings.useStencil     = true;
    bubbleFbo.allocate(fboSettings);

    // Canvas is larger than the window; camera starts centred so edges are hidden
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

	// ----------------------------------------------------
	// IMAGE LOADING & METADATA EXTRACTION
	// ----------------------------------------------------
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
		string filePath = imgDir.getPath(i);
		if (!b->image.load(filePath)) continue;
		b->baseName = ofFilePath::getBaseName(filePath);
		b->isVideo = false;
		b->r = BUBBLE_R;
		b->x = ofRandom(b->r, canvasW - b->r);
		b->y = ofRandom(b->r, canvasH - b->r);

		string xmlPath = "metadata/" + b->baseName + "_meta.xml";
		ofXml xml;

		bool needsCompute = true;
		if (xml.load(xmlPath)) {
			// Accept cache only if all new fields are present
			if (xml.getChild("orbKeypoints") && xml.getChild("edgeDensity") &&
				xml.getChild("luminanceVariance")) {
				b->meanLuminance     = xml.getChild("meanLuminance").getFloatValue();
				b->luminanceVariance = xml.getChild("luminanceVariance").getFloatValue();
				b->edgeDensity       = xml.getChild("edgeDensity").getFloatValue();
				b->texture           = xml.getChild("texture").getFloatValue();
				b->warmness          = xml.getChild("warmness").getFloatValue();
				b->orbKeypoints      = xml.getChild("orbKeypoints").getIntValue();
				needsCompute = false;
			}
		}

		if (needsCompute) {
			ofPixels pix = b->image.getPixels();
			int w = pix.getWidth(), h = pix.getHeight();
			int step = (w * h > 2000000) ? 2 : 1;

			double totalLum = 0, totalLumSq = 0;
			double totalRed = 0, totalBlue = 0;
			double edgeDiffSum = 0;
			long count = 0;

			for (int y = 0; y < h; y += step) {
				for (int x = 0; x < w; x += step) {
					ofColor c = pix.getColor(x, y);
					float lum = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
					totalLum   += lum;
					totalLumSq += lum * lum;
					totalRed   += c.r;
					totalBlue  += c.b;
					count++;
					if (x < w - step) {
						ofColor nc = pix.getColor(x + step, y);
						float nl = 0.299f * nc.r + 0.587f * nc.g + 0.114f * nc.b;
						edgeDiffSum += std::abs(lum - nl);
					}
				}
			}

			if (count > 0) {
				b->meanLuminance     = (float)(totalLum / count);
				b->luminanceVariance = (float)((totalLumSq / count) - (b->meanLuminance * b->meanLuminance));
				b->warmness          = (float)((totalRed / count) - (totalBlue / count));
				b->texture           = (float)(edgeDiffSum / count);
			}

			// Edge density + ORB via OpenCV (using ofxCv::toCv)
			cv::Mat cvMat = ofxCv::toCv(pix);
			cv::Mat gray;
			if      (cvMat.channels() == 4) cv::cvtColor(cvMat, gray, cv::COLOR_RGBA2GRAY);
			else if (cvMat.channels() == 3) cv::cvtColor(cvMat, gray, cv::COLOR_RGB2GRAY);
			else    gray = cvMat.clone();

			// Resize to 640-wide for consistent & fast processing
			cv::Mat small;
			float scale = std::min(1.0f, 640.0f / w);
			cv::resize(gray, small, cv::Size((int)(w * scale), (int)(h * scale)), 0, 0, cv::INTER_AREA);

			cv::Mat edges;
			cv::Canny(small, edges, 50, 150);
			b->edgeDensity = (float)cv::countNonZero(edges) / (float)(small.rows * small.cols);

			auto orb = cv::ORB::create(500);
			std::vector<cv::KeyPoint> kpts;
			orb->detect(small, kpts);
			b->orbKeypoints = (int)kpts.size();

			// Save updated XML
			ofXml out;
			out.appendChild("meanLuminance").set(b->meanLuminance);
			out.appendChild("luminanceVariance").set(b->luminanceVariance);
			out.appendChild("edgeDensity").set(b->edgeDensity);
			out.appendChild("texture").set(b->texture);
			out.appendChild("warmness").set(b->warmness);
			out.appendChild("orbKeypoints").set(b->orbKeypoints);
			out.save(xmlPath);
		}

		bubbles.push_back(std::move(b));
	}

	// ----------------------------------------------------
	// VIDEO LOADING & METADATA EXTRACTION
	// ----------------------------------------------------
	ofDirectory vidDir("multimedia");
	vidDir.allowExt("mp4");
	vidDir.allowExt("mov");
	vidDir.allowExt("avi");
	vidDir.allowExt("mkv");
	vidDir.listDir();

	for (int i = 0; i < (int)vidDir.size(); i++) {
		auto b = std::make_unique<Bubble>();
		string filePath = vidDir.getPath(i);
		if (!b->video.load(filePath)) continue;
		b->baseName = ofFilePath::getBaseName(filePath);
		b->video.setLoopState(OF_LOOP_NORMAL);
		b->video.play();
		b->isVideo = true;
		b->r = BUBBLE_R;
		b->x = ofRandom(b->r, canvasW - b->r);
		b->y = ofRandom(b->r, canvasH - b->r);

		string xmlPath = "metadata/" + b->baseName + "_meta.xml";
		ofXml xml;

		bool needsCompute = true;
		if (xml.load(xmlPath)) {
			if (xml.getChild("motionEnergy") && xml.getChild("videoRhythm")) {
				b->motionEnergy = xml.getChild("motionEnergy").getFloatValue();
				b->videoRhythm  = xml.getChild("videoRhythm").getFloatValue();
				needsCompute = false;
			}
		}

		if (needsCompute) {
			int totalFrames   = b->video.getTotalNumFrames();
			int framesToSample = std::min(20, totalFrames);
			int frameStep     = std::max(1, totalFrames / framesToSample);

			ofPixels lastPix;
			std::vector<double> diffs;

			for (int f = 0; f < totalFrames; f += frameStep) {
				b->video.setFrame(f);
				b->video.update();
				ofPixels curr = b->video.getPixels();
				if (!curr.isAllocated()) continue;

				if (lastPix.isAllocated() && curr.getWidth() == lastPix.getWidth()) {
					int w = curr.getWidth(), h = curr.getHeight();
					const int pStep = 8;
					double sum = 0; int n = 0;
					for (int y = 0; y < h; y += pStep)
						for (int x = 0; x < w; x += pStep) {
							sum += std::abs(curr.getColor(x,y).getBrightness() -
							                lastPix.getColor(x,y).getBrightness());
							n++;
						}
					if (n > 0) diffs.push_back(sum / n);
				}
				lastPix = curr;
			}

			b->video.setFrame(0);
			b->video.play();

			if (!diffs.empty()) {
				double total = 0;
				for (double d : diffs) total += d;
				b->motionEnergy = (float)(total / diffs.size());

				double mean = b->motionEnergy;
				double varSum = 0;
				for (double d : diffs) varSum += (d - mean) * (d - mean);
				b->videoRhythm = (float)std::sqrt(varSum / diffs.size());
			}

			ofXml out;
			out.appendChild("motionEnergy").set(b->motionEnergy);
			out.appendChild("videoRhythm").set(b->videoRhythm);
			out.save(xmlPath);
		}

		bubbles.push_back(std::move(b));
	}

	selectedIndex = bubbles.empty() ? -1 : (int)ofRandom(bubbles.size());
}


// Measures face bounding-box width relative to the webcam frame to detect how
// close the user's face is. Uses hysteresis (frame counters) to avoid flickering.
void ofApp::checkFocusMode() {
    if (faceDetector.blobs.empty()) {
        zoomInFrames  = 0;
        zoomOutFrames = 0;
        return;
    }

    float faceW = faceDetector.blobs[0].boundingRect.width / (float)camW;

    if (!focusedMode) {
        if (faceW > ZOOM_IN_THRESHOLD) {
            if (++zoomInFrames >= ZOOM_FRAME_THRESHOLD) {
                focusedMode  = true;
                zoomInFrames = 0;
            }
        } else {
            zoomInFrames = 0;
        }
    } else {
        if (faceW < ZOOM_OUT_THRESHOLD) {
            if (++zoomOutFrames >= ZOOM_FRAME_THRESHOLD) {
                focusedMode   = false;
                zoomOutFrames = 0;
            }
        } else {
            zoomOutFrames = 0;
        }
    }
}

// Samples a sparse grid of webcam pixels and checks whether the image is almost
// entirely one colour (low variance). Excludes pitch-black (lens cap / power off).
void ofApp::checkCoverState() {
    ofPixels& pix = webcam.getPixels();
    int w = pix.getWidth(), h = pix.getHeight();

    const int step = 12;
    float sumR = 0, sumG = 0, sumB = 0;
    int count = 0;
    for (int y = 0; y < h; y += step) {
        for (int x = 0; x < w; x += step) {
            ofColor c = pix.getColor(x, y);
            sumR += c.r; sumG += c.g; sumB += c.b;
            count++;
        }
    }
    float avgR = sumR / count, avgG = sumG / count, avgB = sumB / count;
    float avgBrightness = (avgR + avgG + avgB) / 3.0f;

    float varSum = 0;
    for (int y = 0; y < h; y += step) {
        for (int x = 0; x < w; x += step) {
            ofColor c = pix.getColor(x, y);
            float dr = c.r - avgR, dg = c.g - avgG, db = c.b - avgB;
            varSum += dr*dr + dg*dg + db*db;
        }
    }
    float variance = varSum / count;

    // Covered = uniform non-black image (finger over lens)
    bool fingerDetected = (variance < 2500.0f && avgBrightness > 5.0f);

    if (fingerDetected) {
        coverFrameCount++;
        // Trigger only on the rising edge so one cover = one shuffle
        if (coverFrameCount == COVER_THRESHOLD && !isCovered) {
            isCovered = true;
            triggerShuffle();
        }
    } else {
        coverFrameCount = 0;
        isCovered = false; // reset so next cover triggers again
    }
}

void ofApp::triggerShuffle() {
    shuffleActive = true;
    shuffleTimer  = SHUFFLE_DURATION;

    // Each bubble gets one fixed random direction for the whole shuffle
    for (auto& b : bubbles) {
        float angle      = ofRandom(TWO_PI);
        b->shuffleDirX   = std::cos(angle);
        b->shuffleDirY   = std::sin(angle);
        b->vx            = b->shuffleDirX * SHUFFLE_SPEED;
        b->vy            = b->shuffleDirY * SHUFFLE_SPEED;
    }
}

// Every frame, steers each bubble back toward its assigned direction at SHUFFLE_SPEED.
// Using a proportional controller so wall bounces and collisions still feel physical
// but the bubble quickly returns to its intended trajectory.
void ofApp::applyShuffleForces(float dt) {
    for (auto& b : bubbles) {
        float targetVx = b->shuffleDirX * SHUFFLE_SPEED;
        float targetVy = b->shuffleDirY * SHUFFLE_SPEED;
        b->vx += (targetVx - b->vx) * SHUFFLE_STEER * dt;
        b->vy += (targetVy - b->vy) * SHUFFLE_STEER * dt;
    }
}

void ofApp::update() {
    float dt = ofGetLastFrameTime();

    webcam.update();
    if (webcam.isFrameNew()) {
        checkCoverState();
        colorImg.setFromPixels(webcam.getPixels());
        grayImg = colorImg;
        faceDetector.findHaarObjects(grayImg);

        checkFocusMode();

        if (!faceDetector.blobs.empty()) {
            faceNormX  = faceDetector.blobs[0].centroid.x / camW - 0.5f; // [-0.5, 0.5]
            faceNormY  = faceDetector.blobs[0].centroid.y / camH - 0.5f;
            faceVisible = true;
        } else {
            faceVisible = false;
        }
    }

    // Face-driven camera pan
    if (faceVisible) {
        float maxCamX = canvasW - ofGetWidth();
        float maxCamY = canvasH - ofGetHeight();

        // Apply dead zone then remap to [-1, 1]
        auto applyDead = [&](float norm) -> float {
            float a = std::abs(norm);
            if (a <= CAM_DEAD_ZONE) return 0.0f;
            float eff = (a - CAM_DEAD_ZONE) / (0.5f - CAM_DEAD_ZONE);
            return ofClamp(eff, 0.0f, 1.0f) * (norm > 0 ? 1.0f : -1.0f);
        };

        float targetCamX = maxCamX * 0.5f + applyDead(faceNormX) * maxCamX * 0.5f;
        float targetCamY = maxCamY * 0.5f + applyDead(faceNormY) * maxCamY * 0.5f;

        // Smooth exponential approach (frame-rate independent)
        float alpha = 1.0f - std::exp(-CAM_SMOOTH * dt);
        camX += (targetCamX - camX) * alpha;
        camY += (targetCamY - camY) * alpha;
    }

    if (shuffleActive) {
        shuffleTimer -= dt;
        if (shuffleTimer <= 0.0f) shuffleActive = false;
    }

    for (auto& b : bubbles) b->update();
    updatePhysics(dt);
}

void ofApp::updatePhysics(float dt) {
    float W = canvasW;
    float H = canvasH;

    // Apply sustained random forces while shuffle is active
    if (shuffleActive) applyShuffleForces(dt);

    // Friction — exponential decay, frame-rate independent
    float drag = std::exp(-1.1f * dt);
    for (auto& b : bubbles) {
        b->vx *= drag;
        b->vy *= drag;
        b->x  += b->vx * dt;
        b->y  += b->vy * dt;
    }

    // Wall bounce
    for (auto& b : bubbles) {
        if (b->x - b->r < 0)   { b->x = b->r;     b->vx =  std::abs(b->vx); }
        if (b->x + b->r > W)   { b->x = W - b->r; b->vx = -std::abs(b->vx); }
        if (b->y - b->r < 0)   { b->y = b->r;     b->vy =  std::abs(b->vy); }
        if (b->y + b->r > H)   { b->y = H - b->r; b->vy = -std::abs(b->vy); }
    }

	if (selectedIndex >= 0 && selectedIndex < (int)bubbles.size() && !shuffleActive) {

		Bubble & magnetBubble = *bubbles[selectedIndex]; // O nosso "Íman" central

		float similarityThreshold = 0.35f; // Quão rigoroso é o agrupamento (0.35 = 35% de tolerância)
		float pullForce = 80.0f; // Força magnética mais forte porque é só uma a puxar

		for (int i = 0; i < (int)bubbles.size(); i++) {
			if (i == selectedIndex) continue; // A imagem não se atrai a si própria

			Bubble & other = *bubbles[i];
			float simDist = getSimilarityDistance(magnetBubble, other);

			// Se a "outra" bolha for parecida com o nosso Íman...
			if (simDist < similarityThreshold) {
				float dx = magnetBubble.x - other.x;
				float dy = magnetBubble.y - other.y;
				float spatialDist = std::sqrt(dx * dx + dy * dy);

				// Puxa a "outra" bolha na direção do Íman (respeitando as colisões)
				if (spatialDist > (magnetBubble.r + other.r) && spatialDist < 2000.0f) {
					float nx = dx / spatialDist;
					float ny = dy / spatialDist;

					// Apenas a "other" se move, a "magnetBubble" serve de âncora visual
					other.vx += nx * pullForce * dt;
					other.vy += ny * pullForce * dt;
				}
			}
		}
	}

    // Circle-circle elastic collision (equal mass)
    int n = (int)bubbles.size();
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            Bubble& a = *bubbles[i];
            Bubble& b = *bubbles[j];

            float dx    = b.x - a.x;
            float dy    = b.y - a.y;
            float dist2 = dx*dx + dy*dy;
            float minD  = a.r + b.r;
            if (dist2 >= minD * minD) continue;

            float dist = std::sqrt(dist2);
            if (dist < 0.001f) { dist = 0.001f; dx = 1; dy = 0; }
            float nx = dx / dist, ny = dy / dist;

            float overlap = (minD - dist) * 0.5f;
            a.x -= nx * overlap;
            a.y -= ny * overlap;
            b.x += nx * overlap;
            b.y += ny * overlap;

            float dvn = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
            if (dvn < 0) {
                a.vx += dvn * nx;
                a.vy += dvn * ny;
                b.vx -= dvn * nx;
                b.vy -= dvn * ny;
            }
        }
    }
}

void ofApp::drawBubble(Bubble& b, bool selected) {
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
        // Animated colour outline — hue cycles over time
        float t   = ofGetElapsedTimef();
        float hue = fmod(t * 50.0f, 255.0f);
        float pulse = 0.6f + 0.4f * sinf(t * 4.0f);
        ofColor gc = ofColor::fromHsb((unsigned char)hue, 220, 255);

        // Outer glow ring
        ofSetColor(gc.r, gc.g, gc.b, (int)(120 * pulse));
        ofSetLineWidth(6);
        ofDrawCircle(b.x, b.y, b.r + 5);

        // Inner solid ring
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

void ofApp::drawFocusedMode() {
	ofBackground(10, 10, 10); // Ultra dark slate background
	if (selectedIndex < 0 || selectedIndex >= (int)bubbles.size()) return;

	Bubble & b = *bubbles[selectedIndex];
	float mw = b.mediaW(), mh = b.mediaH();
	if (mw <= 0 || mh <= 0) return;

	float winW = (float)ofGetWidth();
	float winH = (float)ofGetHeight();

	// ----------------------------------------------------
	// LAYOUT MATH (Split Screen)
	// ----------------------------------------------------
	float panelWidth = winW * 0.35f; // Right panel takes up 35% of space
	float mediaDisplayW = winW - panelWidth; // Left media zone takes up 65%

	// Scale media to fit nicely inside the 65% left screen zone
	float scale = std::min(mediaDisplayW / mw, winH / mh);
	float dw = mw * scale;
	float dh = mh * scale;

	// Centered position inside the left 65% region
	float mediaX = (mediaDisplayW - dw) * 0.5f;
	float mediaY = (winH - dh) * 0.5f;

	// Draw the image or playing video loop
	ofSetColor(255);
	b.drawMedia(mediaX, mediaY, dw, dh);

	// ----------------------------------------------------
	// METADATA CARD DRAWING (Right 35%)
	// ----------------------------------------------------
	float panelX = mediaDisplayW;

	// Draw Background Panel Separator
	ofSetColor(25, 25, 25);
	ofDrawRectangle(panelX, 0, panelWidth, winH);
	ofSetColor(40, 40, 40);
	ofSetLineWidth(2);
	ofDrawLine(panelX, 0, panelX, winH); // Split line border
	ofSetLineWidth(1);

	// Text Padding configurations
	float textX = panelX + 40;
	float textY = 80;

	// Panel Header
	ofSetColor(255);
	ofDrawBitmapString("[ METADATA ENGINE OVERVIEW ]", textX, textY);
	textY += 30;

	ofSetColor(140, 140, 140);
	ofDrawBitmapString("Source: " + b.baseName, textX, textY);
	ofDrawBitmapString("Type: " + string(b.isVideo ? "Video Asset" : "Static Image"), textX, textY + 20);
	textY += 60;

	auto drawBar = [&](float val, float minV, float maxV, ofColor col) {
		ofSetColor(50);
		ofDrawRectangle(textX, textY + 28, 200, 6);
		ofSetColor(col);
		ofDrawRectangle(textX, textY + 28, ofMap(val, minV, maxV, 0, 200, true), 6);
		textY += 55;
	};
	auto drawLabel = [&](const string& label, const string& val) {
		ofSetColor(255);
		ofDrawBitmapString(label, textX, textY);
		ofSetColor(180, 180, 180);
		ofDrawBitmapString(val, textX, textY + 18);
	};

	if (!b.isVideo) {
		drawLabel("Mean Luminance:", ofToString(b.meanLuminance, 1) + " / 255");
		drawBar(b.meanLuminance, 0, 255, ofColor(255, 210, 80));

		drawLabel("Luminance Variance:", ofToString(b.luminanceVariance, 1));
		drawBar(b.luminanceVariance, 0, 3000, ofColor(160, 220, 255));

		drawLabel("Edge Density:", ofToString(b.edgeDensity * 100.0f, 1) + "%");
		drawBar(b.edgeDensity, 0, 0.3f, ofColor(255, 140, 60));

		drawLabel("Texture (local contrast):", ofToString(b.texture, 2));
		drawBar(b.texture, 0, 50, ofColor(100, 200, 180));

		drawLabel("Warmness:", (b.warmness >= 0 ? "Warm " : "Cool ") + ofToString(b.warmness, 1));
		ofSetColor(50);
		ofDrawRectangle(textX, textY + 28, 200, 6);
		ofSetColor(255, 90, 40);
		ofDrawCircle(textX + ofMap(b.warmness, -60, 60, 0, 200, true), textY + 31, 5);
		textY += 55;

		drawLabel("ORB Keypoints:", ofToString(b.orbKeypoints));
		drawBar((float)b.orbKeypoints, 0, 500, ofColor(180, 120, 255));
	} else {
		drawLabel("Motion Energy (avg frame diff):", ofToString(b.motionEnergy, 2));
		drawBar(b.motionEnergy, 0, 30, ofColor(255, 80, 120));

		drawLabel("Video Rhythm (motion variance):", ofToString(b.videoRhythm, 2));
		drawBar(b.videoRhythm, 0, 15, ofColor(230, 80, 230));
	}
}

void ofApp::draw() {
    if (focusedMode) {
        drawFocusedMode();
        return;
    }

    ofBackground(20, 20, 20);

    // Bubbles live in canvas space — shift by camera offset
    ofPushMatrix();
    ofTranslate(-camX, -camY);
    for (int i = 0; i < (int)bubbles.size(); i++)
        drawBubble(*bubbles[i], i == selectedIndex);
    ofPopMatrix();

    // Webcam overlay is always in screen-space corner
    drawWebcam();
}

void ofApp::drawWebcam() {
    int x = margin;
    int y = ofGetHeight() - dispH - margin;

    ofSetColor(0);
    ofDrawRectangle(x - 2, y - 2, dispW + 4, dispH + 4);

    ofSetColor(255);
    webcam.draw(x, y, dispW, dispH);

    if (!faceDetector.blobs.empty()) {
        float sx = (float)dispW / camW;
        float sy = (float)dispH / camH;
        ofNoFill();
        ofSetColor(0, 220, 80);
        ofSetLineWidth(2);
        for (auto& blob : faceDetector.blobs) {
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

void ofApp::keyPressed(int key) {
    if (key == 'r' || key == 'R') loadMedia();
    if (key == OF_KEY_F11 || key == 'f') ofToggleFullscreen();
}

float ofApp::getSimilarityDistance(Bubble & a, Bubble & b) {
	// Se estivermos a comparar um vídeo com uma imagem,
	// podemos dar uma distância base alta, ou focar só no que têm em comum.
	// Aqui vamos focar nas métricas das imagens.

	// 1. Normalizar as diferenças (transformar tudo numa escala de 0.0 a 1.0)
	float diffLum = (a.meanLuminance - b.meanLuminance) / 255.0f;
	float diffWarm = (a.warmness - b.warmness) / 255.0f; // Warmness varia aprox -128 a 128
	float diffEdge = (a.edgeDensity - b.edgeDensity); // Já está entre 0 e 1 (percentagem)
	float diffTex = (a.texture - b.texture) / 100.0f; // Texture costuma ir de 0 a 100

	// 2. Pesos (Podes afinar isto: queres que a cor importe mais que as arestas?)
	float wLum = 1.0f;
	float wWarm = 1.5f; // Vamos dar mais peso à temperatura da cor (Grouping visual mais óbvio)
	float wEdge = 1.0f;
	float wTex = 0.5f;

	// 3. Distância Euclidiana (Teorema de Pitágoras em 4 Dimensões)
	float distSq = wLum * (diffLum * diffLum) + wWarm * (diffWarm * diffWarm) + wEdge * (diffEdge * diffEdge) + wTex * (diffTex * diffTex);

	return std::sqrt(distSq);
}

void ofApp::mousePressed(int x, int y, int button) {
    if (focusedMode) {
        if (selectedIndex >= 0 && selectedIndex < (int)bubbles.size()) {
            Bubble& b = *bubbles[selectedIndex];
            if (b.isVideo) b.video.setPaused(!b.video.isPaused());
        }
        return;
    }

    // Convert screen-space click to canvas space
    float cx = x + camX;
    float cy = y + camY;

    // Pick the topmost bubble whose circle contains the click
    for (int i = (int)bubbles.size() - 1; i >= 0; i--) {
        float dx = cx - bubbles[i]->x;
        float dy = cy - bubbles[i]->y;
        if (dx*dx + dy*dy <= bubbles[i]->r * bubbles[i]->r) {
            selectedIndex = i;
            return;
        }
    }
}
