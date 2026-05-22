#include "ofApp.h"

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

	// Inicialização do estado do ecrã interativo
	imageOffsetX = 0.0f;
	targetImageX = 0.0f; // Começa centralizado em X = 0
	shakeIntensity = 0.0f;
	shakeEndTime = 0.0f;
	lastSwipeTime = 0.0f;
	lastUserCenter.set(0, 0);

	threshold = 35;

	dir.listDir("paintings/");
	dir.allowExt("jpg");
	dir.allowExt("png");
	dir.sort();

	if (dir.size() > 0) {
		images.assign(dir.size(), ofImage());
		luminances.assign(dir.size(), 0.0f);
		edgeDensities.assign(dir.size(), 0.0f);
		keypoints.assign(dir.size(), 0);

		Ptr<ORB> orb = ORB::create(500);

		for (int i = 0; i < (int)dir.size(); i++) {
			images[i].load(dir.getPath(i));
			ofPixels pixels = images[i].getPixels();

			float total = 0;
			for (size_t p = 0; p < pixels.size(); p++) {
				total += pixels.getColor(p).getBrightness();
			}
			luminances[i] = total / pixels.size();

			ofPixels rgbPixels = pixels;
			if (rgbPixels.getNumChannels() != 3) {
				rgbPixels.setImageType(OF_IMAGE_COLOR);
			}

			Mat mat = toCv(rgbPixels);
			Mat gray;
			cvtColor(mat, gray, COLOR_RGB2GRAY);

			Mat edges;
			Canny(gray, edges, 50, 150);
			float edgeCount = countNonZero(edges);
			edgeDensities[i] = edgeCount / (rgbPixels.getWidth() * rgbPixels.getHeight());

			vector<KeyPoint> kps;
			orb->detect(gray, kps);
			keypoints[i] = kps.size();
		}
	}

	vidGrabber.setup(320, 240);

	contourFinder.setMinAreaRadius(35);
	contourFinder.setMaxAreaRadius(250);
	contourFinder.setThreshold(threshold);

	contourFinder.getTracker().setPersistence(15);
	contourFinder.getTracker().setMaximumDistance(32);

	showLabels = true;
}

//--------------------------------------------------------------
void ofApp::update() {
	// --- MOVIMENTO LIVRE NO AMBIENTE 3D (TECLADO E RATO) ---
	ofVec3f lookDir;
	lookDir.x = sin(ofDegToRad(heading)) * cos(ofDegToRad(pitch));
	lookDir.y = sin(ofDegToRad(pitch));
	lookDir.z = -cos(ofDegToRad(heading)) * cos(ofDegToRad(pitch));
	cam.lookAt(cam.getPosition() + lookDir);

	ofVec3f walkDir;
	walkDir.x = sin(ofDegToRad(heading));
	walkDir.z = -cos(ofDegToRad(heading));
	walkDir.y = 0;

	ofVec3f sideDir = walkDir.getCrossed(ofVec3f(0, 1, 0));
	ofVec3f pos = cam.getPosition();

	if (bForward) pos += walkDir * moveSpeed;
	if (bBackward) pos -= walkDir * moveSpeed;
	if (bLeft) pos -= sideDir * moveSpeed;
	if (bRight) pos += sideDir * moveSpeed;

	pos.y = playerHeight;
	cam.setPosition(pos);

	// --- PROCESSAMENTO DE VISÃO (GESTOS DISCRETOS E SHAKING) ---
	vidGrabber.update();
	if (vidGrabber.isFrameNew()) {
		Mat currentFrame = toCv(vidGrabber.getPixels());
		Mat gray;
		cvtColor(currentFrame, gray, COLOR_RGB2GRAY);

		if (bLearnBackground) {
			gray.copyTo(grayBg);
			bLearnBackground = false;
		}

		absdiff(grayBg, gray, grayDiff);

		ofxCv::threshold(grayDiff, threshold);
		erode(grayDiff, grayDiff, Mat());
		dilate(grayDiff, grayDiff, Mat());
		ofxCv::blur(grayDiff, 10);

		contourFinder.findContours(grayDiff);

		if (contourFinder.size() > 0) {
			ofVec2f center = toOf(contourFinder.getCenter(0));
			float currentTime = ofGetElapsedTimef();

			if (lastUserCenter.x != 0 && lastUserCenter.y != 0) {
				// Mede a velocidade e a direção do movimento do corpo entre frames
				ofVec2f velocity = center - lastUserCenter;
				float movementSpeed = velocity.length();

				// 1. Deteção de Gesto Discreto (Swipe) com Cooldown de 0.6 segundos
				if (movementSpeed > 30.0f && (currentTime - lastSwipeTime) > 0.6f) {

					if (velocity.x < -15.0f) {
						// Swipe para a Direita na câmara -> Move a imagem 250px para a direita
						targetImageX += 250.0f;
						lastSwipeTime = currentTime;
					} else if (velocity.x > 15.0f) {
						// Swipe para a Esquerda na câmara -> Move a imagem 250px para a esquerda
						targetImageX -= 250.0f;
						lastSwipeTime = currentTime;
					}

					// Garante que a imagem não sai para fora dos limites do ecrã interativo
					targetImageX = ofClamp(targetImageX, -800.0f, 800.0f);
				}

				// 2. Deteção de Strong Movement (Ativação do Tremor/Shake)
				if (movementSpeed > 45.0f) {
					shakeIntensity = ofMap(movementSpeed, 45, 120, 8.0f, 35.0f, true);
					shakeEndTime = currentTime + 1.5f; // Mantém o tremor ativo por 1.5s
				}
			}
			lastUserCenter = center;
		} else {
			lastUserCenter.set(0, 0);
		}
	}

	// Interpolação linear para fazer a imagem deslizar suavemente até à nova posição do Swipe
	imageOffsetX += (targetImageX - imageOffsetX) * 0.15f;

	// Processamento do declínio (decay) do tremor
	if (ofGetElapsedTimef() > shakeEndTime) {
		shakeIntensity = 0.0f;
	} else {
		shakeIntensity *= 0.88f; // Amortece o efeito progressivamente
	}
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

	// --- Desenho das Primitivas Geométricas (Chão e Teto) ---
	ofSetColor(50, 50, 50);
	ofPushMatrix();
	ofTranslate(0, -hh, 0);
	ofRotateDeg(-90, 1, 0, 0);
	ofDrawRectangle(-hw, -hd, w, d);
	ofPopMatrix();

	ofSetColor(180, 180, 180);
	ofPushMatrix();
	ofTranslate(0, hh, 0);
	ofRotateDeg(90, 1, 0, 0);
	ofDrawRectangle(-hw, -hd, w, d);
	ofPopMatrix();

	// --- Renderização do Cubo de Paredes ---
	ofSetColor(0, 0, 0);
	ofPushMatrix();
	ofTranslate(0, 0, -hd);
	ofDrawPlane(0, 0, w, h);
	ofPopMatrix();

	ofSetColor(255);
	wallTexture.getTexture().bind();

	ofPushMatrix();
	ofTranslate(0, 0, hd);
	ofRotateDeg(180, 0, 1, 0);
	ofDrawPlane(0, 0, w, h);
	ofPopMatrix();

	ofPushMatrix();
	ofTranslate(-hw, 0, 0);
	ofRotateDeg(90, 0, 1, 0);
	ofDrawPlane(0, 0, d, h);
	ofPopMatrix();

	ofPushMatrix();
	ofTranslate(hw, 0, 0);
	ofRotateDeg(-90, 0, 1, 0);
	ofDrawPlane(0, 0, d, h);
	ofPopMatrix();

	wallTexture.getTexture().unbind();

	// --- DESENHO DO ECRÃ INTERATIVO (PAREDE DO FUNDO) ---
	ofSetColor(255);
	float offset = 4.0f;

	float frameWidth = 2200.0f;
	float frameHeight = 600.0f;
	float imgBaseWidth = 400.0f;
	float imgBaseHeight = 400.0f;

	if (images.size() >= 1) {
		ofPushMatrix();
		ofTranslate(0, 0, -hd + offset);

		// Desenha o Ecrã Fixo de Fundo (Moldura Cinzenta Escura)
		ofSetColor(30, 30, 30);
		ofDrawRectangle(-frameWidth / 2, -frameHeight / 2, frameWidth, frameHeight);

		// Sub-matriz de transformações exclusivas da obra de arte
		ofPushMatrix();

		// Aplica o tremor estocástico (Shake) se houver um strong movement detetado
		float currentShakeX = ofRandom(-shakeIntensity, shakeIntensity);
		float currentShakeY = ofRandom(-shakeIntensity, shakeIntensity);

		// Translação baseada no Swipe Discreto + Animação de tremor
		ofTranslate(imageOffsetX + currentShakeX, currentShakeY, 5.0f);

		// Desenha a imagem (Tamanho fixo conforme pediste, sem alterações na escala)
		ofSetColor(255);
		images[0].draw(-imgBaseWidth / 2, -imgBaseHeight / 2, imgBaseWidth, imgBaseHeight);
		ofPopMatrix();

		// Métricas desenhadas de forma estática e perfeitamente centradas no fundo do ecrã
		ofPushMatrix();
		ofTranslate(0, 0, 6.0f);
		ofSetColor(255);
		string metricText = "Luminancia: " + ofToString(luminances[0], 1) + " | Edges: " + ofToString(edgeDensities[0], 3) + " | Keypoints: " + ofToString(keypoints[0]);

		float textWidth = metricText.length() * 8;
		ofDrawBitmapString(metricText, -textWidth / 2, frameHeight / 2 - 25);
		ofPopMatrix();

		ofPopMatrix();
	}

	cam.end();

	// Feedback visual do tratamento binário do OpenCV (Canto Superior Esquerdo)
	ofSetColor(255);
	if (!grayDiff.empty()) {
		ofxCv::drawMat(grayDiff, 20, 20, 160, 120);
	}
}

// --- Input Handling ---
void ofApp::keyPressed(int key) {
	if (key == 'w' || key == 'W') bForward = true;
	if (key == 's' || key == 'S') bBackward = true;
	if (key == 'a' || key == 'A') bLeft = true;
	if (key == 'd' || key == 'D') bRight = true;

	if (key == ' ') {
		bLearnBackground = true;
	}

	if (key == '+' || key == '=') {
		threshold = ofClamp(threshold + 2, 0, 255);
		contourFinder.setThreshold(threshold);
		ofLog() << "Novo Threshold: " << threshold;
	}
	if (key == '-' || key == '_') {
		threshold = ofClamp(threshold - 2, 0, 255);
		contourFinder.setThreshold(threshold);
		ofLog() << "Novo Threshold: " << threshold;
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


