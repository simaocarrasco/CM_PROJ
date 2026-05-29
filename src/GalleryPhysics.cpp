#include "GalleryPhysics.h"
#include "FeatureExtractor.h"
#include <algorithm>
#include <cmath>

void GalleryPhysics::update(float dt, std::vector<std::unique_ptr<Bubble>>& bubbles,
                             float canvasW, float canvasH) {
    if (hotColdActive) {
        hotColdTimer -= dt;
        if (hotColdTimer <= 0.0f) hotColdActive = false;
        else applyHotColdForces(dt, bubbles);
    }
    if (hotColdPopupTimer > 0.0f) hotColdPopupTimer -= dt;

    if (reorganizeMode && reorganizeTimer > 0.0f) {
        reorganizeTimer -= dt;
        if (reorganizeTimer < 0.0f) reorganizeTimer = 0.0f;
		applyReorganizeForces(dt, bubbles, canvasW, canvasH);
	}

    // Exponential friction — frame-rate independent
    float drag = std::exp(-1.1f * dt);
    for (auto& b : bubbles) {
        b->vx *= drag;
        b->vy *= drag;
        b->x  += b->vx * dt;
        b->y  += b->vy * dt;
    }

    // Wall bounce
    for (auto& b : bubbles) {
        if (b->x - b->r < 0)       { b->x = b->r;           b->vx =  std::abs(b->vx); }
        if (b->x + b->r > canvasW) { b->x = canvasW - b->r; b->vx = -std::abs(b->vx); }
        if (b->y - b->r < 0)       { b->y = b->r;           b->vy =  std::abs(b->vy); }
        if (b->y + b->r > canvasH) { b->y = canvasH - b->r; b->vy = -std::abs(b->vy); }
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
            a.x -= nx * overlap; a.y -= ny * overlap;
            b.x += nx * overlap; b.y += ny * overlap;

            float dvn = (b.vx - a.vx)*nx + (b.vy - a.vy)*ny;
            if (dvn < 0) {
                a.vx += dvn * nx; a.vy += dvn * ny;
                b.vx -= dvn * nx; b.vy -= dvn * ny;
            }
        }
    }
}

void GalleryPhysics::triggerHotCold(std::vector<std::unique_ptr<Bubble>>& bubbles) {
    hotColdWarmIdx = hotColdColdIdx = -1;
    float maxWarm = -1e9f, minWarm = 1e9f;

    for (int i = 0; i < (int)bubbles.size(); i++) {
        if (bubbles[i]->isVideo) continue;
        float w = bubbles[i]->warmness;
        if (hotColdWarmIdx == -1 || w > maxWarm) { maxWarm = w; hotColdWarmIdx = i; }
        if (hotColdColdIdx == -1 || w < minWarm) { minWarm = w; hotColdColdIdx = i; }
    }
    if (hotColdWarmIdx == -1) return;

    hotColdActive     = true;
    hotColdTimer      = HOTCOLD_DURATION;
    hotColdPopupText  = "Warm ^   |   Cold v";
    hotColdPopupTimer = HOTCOLD_POPUP_DURATION;

    bubbles[hotColdWarmIdx]->vx = 0;
    bubbles[hotColdWarmIdx]->vy = -HOTCOLD_SPEED;
    if (hotColdColdIdx != hotColdWarmIdx) {
        bubbles[hotColdColdIdx]->vx = 0;
        bubbles[hotColdColdIdx]->vy =  HOTCOLD_SPEED;
    }
}

void GalleryPhysics::applyHotColdForces(float dt, std::vector<std::unique_ptr<Bubble>>& bubbles) {
    auto steer = [&](Bubble& b, float targetVy) {
        b.vx += (0.0f     - b.vx) * HOTCOLD_STEER * dt;
        b.vy += (targetVy - b.vy) * HOTCOLD_STEER * dt;
    };
    if (hotColdWarmIdx >= 0 && hotColdWarmIdx < (int)bubbles.size())
        steer(*bubbles[hotColdWarmIdx], -HOTCOLD_SPEED);
    if (hotColdColdIdx >= 0 && hotColdColdIdx < (int)bubbles.size() &&
        hotColdColdIdx != hotColdWarmIdx)
        steer(*bubbles[hotColdColdIdx],  HOTCOLD_SPEED);
}

void GalleryPhysics::enterReorganizeMode(std::vector<std::unique_ptr<Bubble>>& bubbles,
                                          float canvasW, float canvasH) {
    std::vector<Bubble*> imgs;
    for (auto& b : bubbles) if (!b->isVideo) imgs.push_back(b.get());
    if (imgs.empty()) return;

    poleLowX  = canvasW * 0.15f;  poleLowY  = canvasH * 0.5f;
    poleHighX = canvasW * 0.85f;  poleHighY = canvasH * 0.5f;

    std::vector<float> vals;
    vals.reserve(imgs.size());
    for (Bubble* b : imgs) vals.push_back(FeatureExtractor::getFeatureValue(*b, reorganizeParamIdx));

    std::vector<float> sorted = vals;
    std::sort(sorted.begin(), sorted.end());
    float median = sorted[sorted.size() / 2];

    for (int i = 0; i < (int)imgs.size(); i++) {
        bool goHigh = vals[i] >= median;
        imgs[i]->reorgTargetX = goHigh ? poleHighX : poleLowX;
        imgs[i]->reorgTargetY = goHigh ? poleHighY : poleLowY;
    }

    reorganizeTimer = REORG_DURATION;
}

void GalleryPhysics::applyReorganizeForces(float dt, std::vector<std::unique_ptr<Bubble>> & bubbles, float canvasW, float canvasH) {
	float cx = canvasW * 0.5f;
	float cy = canvasH * 0.5f;

	// 1. Puxar tudo suavemente para o centro (para a galeria não se espalhar para o infinito)
	for (auto & b : bubbles) {
		if (b->isVideo) continue; // Ignoramos os vídeos neste modo por agora
		float dx = cx - b->x;
		float dy = cy - b->y;
		float dist = std::sqrt(dx * dx + dy * dy);
		if (dist > 10.0f) {
			b->vx += (dx / dist) * 35.0f * dt;
			b->vy += (dy / dist) * 35.0f * dt;
		}
	}

	// 2. Gravidade baseada na Semelhança (N-Body Physics)
	int n = (int)bubbles.size();
	for (int i = 0; i < n; i++) {
		if (bubbles[i]->isVideo) continue;

		// Comparamos cada bolha com todas as outras (3ª Lei de Newton)
		for (int j = i + 1; j < n; j++) {
			if (bubbles[j]->isVideo) continue;

			// CHAMAMOS A TUA FUNÇÃO! (Geralmente retorna um valor entre 0.0 e 3.0)
			float featDist = FeatureExtractor::computeDistance(*bubbles[i], *bubbles[j]);

			float forceMag = 0.0f;

			// MAPEAR A DISTÂNCIA MATEMÁTICA PARA FORÇA FÍSICA
			if (featDist < 0.9f) {
				// Muito parecidos: Atração forte! (Quanto menor a dist, maior a força)
				forceMag = (0.9f - featDist) * 400.0f;
			} else {
				// Diferentes: Repulsão suave para se separarem em "ilhas"
				forceMag = -45.0f;
			}

			// Calcular o vetor de direção entre as duas bolhas
			float dx = bubbles[j]->x - bubbles[i]->x;
			float dy = bubbles[j]->y - bubbles[i]->y;
			float physDist = std::sqrt(dx * dx + dy * dy);

			if (physDist > 0.1f) {
				float nx = dx / physDist;
				float ny = dy / physDist;

				// Aplicar a força de atração/repulsão a ambas as bolhas ao mesmo tempo
				bubbles[i]->vx += nx * forceMag * dt;
				bubbles[i]->vy += ny * forceMag * dt;
				bubbles[j]->vx -= nx * forceMag * dt;
				bubbles[j]->vy -= ny * forceMag * dt;
			}
		}
	}
}

void GalleryPhysics::setReorganizeMode(bool active, std::vector<std::unique_ptr<Bubble>>& bubbles,
                                        float canvasW, float canvasH) {
    reorganizeMode = active;
    if (active) enterReorganizeMode(bubbles, canvasW, canvasH);
    else        reorganizeTimer = 0.0f;
}

void GalleryPhysics::cycleReorgParam(int delta, std::vector<std::unique_ptr<Bubble>>& bubbles,
                                      float canvasW, float canvasH) {
    reorganizeParamIdx = (reorganizeParamIdx + delta + REORG_PARAM_COUNT) % REORG_PARAM_COUNT;
    enterReorganizeMode(bubbles, canvasW, canvasH);
}
