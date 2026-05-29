#include "GalleryRenderer.h"
#include "FeatureExtractor.h"
#include "GalleryPhysics.h"
#include "WebcamController.h"
#include <algorithm>
#include <cmath>

void GalleryRenderer::setup() {
	ofFbo::Settings s;
	s.width = FBO_SIZE;
	s.height = FBO_SIZE;
	s.internalformat = GL_RGBA;
	s.useDepth = false;
	s.useStencil = true;
	bubbleFbo.allocate(s);
}

void GalleryRenderer::drawBubble(Bubble & b, bool selected) {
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
		float diam = b.r * 2.0f;
		float scale = std::max(diam / mw, diam / mh);
		float dw = mw * scale;
		float dh = mh * scale;
		ofSetColor(255);
		b.drawMedia(cx - dw * 0.5f, cx - dh * 0.5f, dw, dh);
	}

	glDisable(GL_STENCIL_TEST);
	ofEnableAlphaBlending();
	bubbleFbo.end();

	ofSetColor(255);
	// Desenha o FBO no centro, o ofTranslate na função drawGallery já colocou isto no 3D
	bubbleFbo.draw(-cx, -cx);

	ofNoFill();
	if (selected) {
		float t = ofGetElapsedTimef();
		float hue = fmod(t * 50.0f, 255.0f);
		float pulse = 0.6f + 0.4f * sinf(t * 4.0f);
		ofColor gc = ofColor::fromHsb((unsigned char)hue, 220, 255);

		ofSetColor(gc.r, gc.g, gc.b, (int)(120 * pulse));
		ofSetLineWidth(6);
		ofDrawCircle(0, 0, b.r + 5);

		ofSetColor(gc.r, gc.g, gc.b, 255);
		ofSetLineWidth(2.5f);
		ofDrawCircle(0, 0, b.r + 1);
	} else {
		ofSetColor(255, 255, 255, 160);
		ofSetLineWidth(2);
		ofDrawCircle(0, 0, b.r);
	}
	ofFill();
	ofSetLineWidth(1);
}

void GalleryRenderer::drawReorganizePoles(const GalleryPhysics & physics) {
	int idx = physics.getReorgParamIdx();

	ofNoFill();
	ofSetLineWidth(2);

	ofPushMatrix();
	ofTranslate(physics.getPoleLowX(), physics.getPoleLowY(), 0);
	ofSetColor(100, 150, 255, 60);
	ofDrawCircle(0, 0, 140);
	ofFill();
	ofSetColor(100, 150, 255, 200);
	ofDrawCircle(0, 0, 8);
	ofDrawBitmapString(string("Low ") + FeatureExtractor::FEATURE_NAMES[idx], -40, 165);
	ofPopMatrix();

	ofNoFill();
	ofPushMatrix();
	ofTranslate(physics.getPoleHighX(), physics.getPoleHighY(), 0);
	ofSetColor(255, 140, 80, 60);
	ofDrawCircle(0, 0, 140);
	ofFill();
	ofSetColor(255, 140, 80, 200);
	ofDrawCircle(0, 0, 8);
	ofDrawBitmapString(string("High ") + FeatureExtractor::FEATURE_NAMES[idx], -40, 165);
	ofPopMatrix();

	ofSetLineWidth(1);
	ofFill();
}

void GalleryRenderer::drawGallery(const std::vector<std::unique_ptr<Bubble>> & bubbles,
	int selectedIdx, const GalleryPhysics & physics,
	float canvasW, float canvasH, float canvasD) {

	ofBackground(15, 15, 18);
	ofEnableDepthTest(); // Ativar Colisão de Profundidade 3D

	// --- EFEITO FOG ---
	GLfloat fogColor[4] = { 15.0f / 255.0f, 15.0f / 255.0f, 18.0f / 255.0f, 1.0f };
	glFogi(GL_FOG_MODE, GL_LINEAR);
	glFogfv(GL_FOG_COLOR, fogColor);
	glFogf(GL_FOG_START, 600.0f);
	glFogf(GL_FOG_END, 2500.0f);
	glEnable(GL_FOG);

	// ==========================================
	// --- DESENHAR A SALA 3D ---
	// ==========================================
	ofPushStyle();
	float backZ = -20.0f; // Parede do fundo (encostada mesmo atrás das bolhas, que estão no z=0)
	float frontZ = canvasD; // Onde a sala começa (vem de trás da câmara até à parede)

	// Parede de Exposição (Fundo)
	ofSetColor(25, 25, 30);
	ofDrawRectangle(0, 0, backZ, canvasW, canvasH);

	// Chão
	ofSetColor(30, 30, 35);
	ofBeginShape();
	ofVertex(0, canvasH, frontZ);
	ofVertex(canvasW, canvasH, frontZ);
	ofVertex(canvasW, canvasH, backZ);
	ofVertex(0, canvasH, backZ);
	ofEndShape();

	// Teto
	ofSetColor(30, 30, 35);
	ofBeginShape();
	ofVertex(0, 0, frontZ);
	ofVertex(canvasW, 0, frontZ);
	ofVertex(canvasW, 0, backZ);
	ofVertex(0, 0, backZ);
	ofEndShape();

	// Parede Esquerda
	ofSetColor(20, 20, 25);
	ofBeginShape();
	ofVertex(0, 0, frontZ);
	ofVertex(0, canvasH, frontZ);
	ofVertex(0, canvasH, backZ);
	ofVertex(0, 0, backZ);
	ofEndShape();

	// Parede Direita
	ofSetColor(20, 20, 25);
	ofBeginShape();
	ofVertex(canvasW, 0, frontZ);
	ofVertex(canvasW, canvasH, frontZ);
	ofVertex(canvasW, canvasH, backZ);
	ofVertex(canvasW, 0, backZ);
	ofEndShape();

	// Grelha no chão e nas paredes para dar perspetiva
	ofSetColor(60, 60, 80);
	ofSetLineWidth(1);
	float gridSize = 200.0f;
	for (float x = 0; x <= canvasW; x += gridSize) {
		ofDrawLine(x, canvasH, frontZ, x, canvasH, backZ);
	}
	for (float z = backZ; z <= frontZ; z += gridSize) {
		ofDrawLine(0, canvasH, z, canvasW, canvasH, z);
	}

	// Arestas da sala (Cantos)
	ofSetColor(100, 100, 120);
	ofDrawLine(0, 0, frontZ, 0, 0, backZ);
	ofDrawLine(canvasW, 0, frontZ, canvasW, 0, backZ);
	ofDrawLine(0, canvasH, frontZ, 0, canvasH, backZ);
	ofDrawLine(canvasW, canvasH, frontZ, canvasW, canvasH, backZ);
	ofPopStyle();
	// ==========================================

	if (physics.isReorganizeMode())
		drawReorganizePoles(physics);

	for (int i = 0; i < (int)bubbles.size(); i++) {
		ofPushMatrix();
		ofTranslate(bubbles[i]->x, bubbles[i]->y, bubbles[i]->z); // Move o desenho no espaço
		drawBubble(*bubbles[i], i == selectedIdx);
		ofPopMatrix();
	}

	glDisable(GL_FOG);
	ofDisableDepthTest(); // Muito importante para os textos não ficarem "escondidos"
}

void GalleryRenderer::drawFocusedMode3D(Bubble & b, float canvasW, float canvasH) {
	float mw = b.mediaW(), mh = b.mediaH();
	if (mw <= 0 || mh <= 0) return;

	// 1. Escurecer ligeiramente a galeria lá atrás
	ofSetColor(0, 0, 0, 200);
	ofDrawRectangle(0, 0, 5, canvasW, canvasH); // Desenhado no Z=5 (tapando as bolhas que estão no Z=0)

	ofPushMatrix();
	// 2. Trazer o painel de métricas e a imagem mais para a frente (Z=10) para o "holograma" flutuar na parede
	ofTranslate(0, 0, 10);

	float panelWidth = canvasW * 0.35f;
	float mediaDisplayW = canvasW - panelWidth;
	float scale = std::min(mediaDisplayW / mw, canvasH / mh);
	float dw = mw * scale, dh = mh * scale;
	float mediaX = (mediaDisplayW - dw) * 0.5f;
	float mediaY = (canvasH - dh) * 0.5f;

	// Desenhar a Imagem/Vídeo
	ofSetColor(255);
	b.drawMedia(mediaX, mediaY, dw, dh);

	// Desenhar o painel lateral com as métricas
	float panelX = mediaDisplayW;
	ofSetColor(25, 25, 25, 240); // Ligeiramente transparente
	ofDrawRectangle(panelX, 0, panelWidth, canvasH);

	ofSetColor(80, 80, 80);
	ofSetLineWidth(2);
	ofDrawLine(panelX, 0, panelX, canvasH);
	ofSetLineWidth(1);

	// Desenhar o texto das métricas projetado na parede!
	float textX = panelX + 60;
	float textY = canvasH * 0.2f;

	auto drawLabel = [&](const string & label, const string & val) {
		ofSetColor(255);
		ofDrawBitmapString(label, textX, textY);
		ofSetColor(180, 180, 180);
		ofDrawBitmapString(val, textX, textY + 25);
		textY += 60;
	};

	if (!b.isVideo) {
		drawLabel("Mean Luminance:", ofToString(b.meanLuminance, 1) + " / 255");
		drawLabel("Luminance Variance:", ofToString(b.luminanceVariance, 1));
		drawLabel("Edge Density:", ofToString(b.edgeDensity * 100.0f, 1) + "%");
		drawLabel("Texture:", ofToString(b.texture, 2));
		drawLabel("Warmness:", (b.warmness >= 0 ? "Warm " : "Cool ") + ofToString(b.warmness, 1));
		drawLabel("ORB Keypoints:", ofToString(b.orbKeypoints));
	} else {
		drawLabel("Motion Energy:", ofToString(b.motionEnergy, 2));
		drawLabel("Video Rhythm:", ofToString(b.videoRhythm, 2));
	}

	ofPopMatrix();
}

void GalleryRenderer::drawWebcam(WebcamController & input) {
	const int dispW = 320, dispH = 240, margin = 10;
	int x = margin;
	int y = ofGetHeight() - dispH - margin;

	ofSetColor(0);
	ofDrawRectangle(x - 2, y - 2, dispW + 4, dispH + 4);
	ofSetColor(255);
	input.getWebcam().draw(x, y, dispW, dispH);

	auto & blobs = input.getFaceDetector().blobs;
	if (!blobs.empty()) {
		float sx = (float)dispW / input.getWidth();
		float sy = (float)dispH / input.getHeight();
		ofNoFill();
		ofSetColor(0, 220, 80);
		ofSetLineWidth(2);
		for (auto & blob : blobs) {
			ofDrawRectangle(
				x + blob.boundingRect.x * sx,
				y + blob.boundingRect.y * sy,
				blob.boundingRect.width * sx,
				blob.boundingRect.height * sy);
		}
		ofFill();
		ofSetLineWidth(1);
	}
}

ofRectangle GalleryRenderer::drawHUD(const GalleryPhysics & physics) {
	float bx = ofGetWidth() - 175.0f, by = 15.0f, bw = 165.0f, bh = 36.0f;
	ofRectangle btnRect(bx, by, bw, bh);

	ofSetColor(physics.isReorganizeMode() ? ofColor(190, 50, 50) : ofColor(50, 160, 70));
	ofDrawRectangle(btnRect);
	ofSetColor(255);
	ofDrawBitmapString(physics.isReorganizeMode() ? "EXIT REORGANIZE" : "  REORGANIZE",
		bx + 8, by + 24);

	if (physics.isReorganizeMode()) {
		float winW = ofGetWidth();
		ofSetColor(0, 0, 0, 140);
		ofDrawRectangle(0, 58, winW, 38);

		string hud = string("Sorting by: ") + FeatureExtractor::FEATURE_NAMES[physics.getReorgParamIdx()]
			+ "    [swipe left / right to change]";
		ofSetColor(255, 220, 80);
		ofDrawBitmapString(hud, 14, 82);

		if (physics.getReorgTimer() > 0.0f) {
			float prog = physics.getReorgTimer() / GalleryPhysics::REORG_DURATION;
			ofSetColor(255, 220, 80, 50);
			ofDrawRectangle(0, 96, winW * prog, 4);
		}
	}
	return btnRect;
}

void GalleryRenderer::drawSwipeLabel(const string & label, float timer) {
	if (timer <= 0.0f) return;
	float alpha = ofClamp(timer / SWIPE_DISPLAY_DURATION, 0.0f, 1.0f);
	float winW = (float)ofGetWidth();
	float winH = (float)ofGetHeight();
	float scale = 3.0f;
	float charW = 8.0f * scale;
	float charH = 13.0f * scale;
	float textW = (float)label.size() * charW;

	ofSetColor(0, 0, 0, (int)(160 * alpha));
	ofDrawRectangle(0, winH * 0.42f, winW, charH + 40);

	ofPushMatrix();
	ofTranslate((winW - textW) * 0.5f, winH * 0.42f + charH + 10);
	ofScale(scale, scale);
	ofSetColor(255, 220, 50, (int)(255 * alpha));
	ofDrawBitmapString(label, 0, 0);
	ofPopMatrix();
	ofSetColor(255);
}

void GalleryRenderer::drawHotColdPopup(const string & text, float timer) {
	if (timer <= 0.0f) return;
	float alpha = ofClamp(timer / HOTCOLD_POPUP_DURATION, 0.0f, 1.0f);
	float winW = ofGetWidth();
	ofSetColor(0, 0, 0, (int)(170 * alpha));
	ofDrawRectangle(0, 12, winW, 40);
	ofSetColor(255, 200, 80, (int)(255 * alpha));
	ofDrawBitmapString(text, winW * 0.5f - text.size() * 4, 38);
	ofSetColor(255);
}
