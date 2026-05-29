#pragma once
#include "Bubble.h"
#include <vector>
#include <memory>

class GalleryPhysics;
class WebcamController;

// Handles all OpenGL/OF rendering: bubble FBO, focused media view,
// webcam overlay, reorganize HUD, and transient feedback overlays.
class GalleryRenderer {
public:
    void setup();

    // Gallery view: bubbles on the virtual canvas with camera offset applied
    void drawGallery(const std::vector<std::unique_ptr<Bubble>>& bubbles,
                     int selectedIdx, float camX, float camY,
                     const GalleryPhysics& physics);

    // Focused view: selected media fullscreen with metadata card on the right
    void drawFocusedMode(Bubble& selected);

    // Webcam overlay with face detection rectangles
    void drawWebcam(WebcamController& input);

    // Reorganize button + parameter HUD; returns the button rect for click testing
    ofRectangle drawHUD(const GalleryPhysics& physics);

    // Transient overlays (drawn over everything regardless of mode)
    void drawSwipeLabel(const string& label, float timer);
    void drawHotColdPopup(const string& text, float timer);

private:
    void drawBubble(Bubble& b, bool selected);
    void drawReorganizePoles(const GalleryPhysics& physics);

    ofFbo bubbleFbo;

    static constexpr float SWIPE_DISPLAY_DURATION = 1.5f;
    static constexpr float HOTCOLD_POPUP_DURATION = 2.5f;
};
