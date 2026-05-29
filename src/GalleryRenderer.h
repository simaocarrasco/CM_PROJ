#pragma once
#include "Bubble.h"
#include <memory>
#include <vector>

class GalleryPhysics;
class WebcamController;

class GalleryRenderer {
public:
	void setup();

	void drawGallery(const std::vector<std::unique_ptr<Bubble>> & bubbles,
		int selectedIdx, const GalleryPhysics & physics,
		float canvasW, float canvasH, float canvasD);

	// --- ALTERADO: Agora é um painel 3D projetado na parede ---
	void drawFocusedMode3D(Bubble & selected, float canvasW, float canvasH);

	void drawWebcam(WebcamController & input);
	ofRectangle drawHUD(const GalleryPhysics & physics);
	void drawSwipeLabel(const string & label, float timer);
	void drawHotColdPopup(const string & text, float timer);

private:
	void drawBubble(Bubble & b, bool selected);
	void drawReorganizePoles(const GalleryPhysics & physics);

	ofFbo bubbleFbo;

	static constexpr float SWIPE_DISPLAY_DURATION = 1.5f;
	static constexpr float HOTCOLD_POPUP_DURATION = 2.5f;
};
