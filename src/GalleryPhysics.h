#pragma once
#include "Bubble.h"
#include <vector>
#include <memory>

// Handles all simulation: inertia, friction, wall bounce, circle collisions,
// hot/cold temperature-driven movement, and reorganize pole attraction.
class GalleryPhysics {
public:
    void update(float dt, std::vector<std::unique_ptr<Bubble>>& bubbles,
                float canvasW, float canvasH);

    // Hot/cold: moves the warmest image up and the coolest image down
    void triggerHotCold(std::vector<std::unique_ptr<Bubble>>& bubbles);
    bool          isHotColdActive() const { return hotColdActive;    }
    const string& getHotColdText()  const { return hotColdPopupText; }
    float         getHotColdTimer() const { return hotColdPopupTimer;}

    // Reorganize: splits images into two poles by a chosen feature's median value
    void setReorganizeMode(bool active, std::vector<std::unique_ptr<Bubble>>& bubbles,
                           float canvasW, float canvasH);
    void cycleReorgParam(int delta, std::vector<std::unique_ptr<Bubble>>& bubbles,
                         float canvasW, float canvasH);
    bool  isReorganizeMode() const { return reorganizeMode;     }
    int   getReorgParamIdx() const { return reorganizeParamIdx; }
    float getReorgTimer()    const { return reorganizeTimer;    }
    float getPoleLowX()      const { return poleLowX;           }
    float getPoleLowY()      const { return poleLowY;           }
    float getPoleHighX()     const { return poleHighX;          }
    float getPoleHighY()     const { return poleHighY;          }

    static constexpr float REORG_DURATION = 16.0f;

private:
    void applyHotColdForces(float dt, std::vector<std::unique_ptr<Bubble>>& bubbles);
	void applyReorganizeForces(float dt, std::vector<std::unique_ptr<Bubble>> & bubbles, float canvasW, float canvasH);		
	void enterReorganizeMode(std::vector<std::unique_ptr<Bubble>> & bubbles,
                             float canvasW, float canvasH);

    bool   hotColdActive     = false;
    float  hotColdTimer      = 0.0f;
    int    hotColdWarmIdx    = -1;
    int    hotColdColdIdx    = -1;
    string hotColdPopupText;
    float  hotColdPopupTimer = 0.0f;

    bool   reorganizeMode     = false;
    int    reorganizeParamIdx = 0;
    float  reorganizeTimer    = 0.0f;
    float  poleLowX  = 0, poleLowY  = 0;
    float  poleHighX = 0, poleHighY = 0;

    static constexpr float HOTCOLD_DURATION       = 6.0f;
    static constexpr float HOTCOLD_SPEED          = 160.0f;
    static constexpr float HOTCOLD_STEER          = 4.0f;
    static constexpr float HOTCOLD_POPUP_DURATION = 2.5f;
    static constexpr int   REORG_PARAM_COUNT      = 6;
    static constexpr float REORG_FORCE            = 170.0f;
};
