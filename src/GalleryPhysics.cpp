#include "GalleryPhysics.h"
#include "FeatureExtractor.h"
#include <algorithm>
#include <cmath>

void GalleryPhysics::update(float dt, std::vector<std::unique_ptr<Bubble>> & bubbles,
	float canvasW, float canvasH) {
	if (hotColdActive) {
		hotColdTimer -= dt;
		if (hotColdTimer <= 0.0f)
			hotColdActive = false;
		else
			applyHotColdForces(dt, bubbles);
	}
	if (hotColdPopupTimer > 0.0f) hotColdPopupTimer -= dt;

	if (reorganizeMode && reorganizeTimer > 0.0f) {
		reorganizeTimer -= dt;
		if (reorganizeTimer < 0.0f) reorganizeTimer = 0.0f;
		applyReorganizeForces(dt, bubbles);
	}

	// Fricção Exponencial no Espaço 3D
	float drag = std::exp(-1.1f * dt);
	for (auto & b : bubbles) {
		b->vx *= drag;
		b->vy *= drag;
		b->vz *= drag;
		b->x += b->vx * dt;
		b->y += b->vy * dt;
		b->z += b->vz * dt;
	}

	// Wall bounce com o limite do Canvas de Fundo (z=-2000 a z=0)
	for (auto & b : bubbles) {
		if (b->x - b->r < 0) {
			b->x = b->r;
			b->vx = std::abs(b->vx);
		}
		if (b->x + b->r > canvasW) {
			b->x = canvasW - b->r;
			b->vx = -std::abs(b->vx);
		}
		if (b->y - b->r < 0) {
			b->y = b->r;
			b->vy = std::abs(b->vy);
		}
		if (b->y + b->r > canvasH) {
			b->y = canvasH - b->r;
			b->vy = -std::abs(b->vy);
		}
		if (b->z < -2000) {
			b->z = -2000;
			b->vz = std::abs(b->vz);
		}
		if (b->z > 0) {
			b->z = 0;
			b->vz = -std::abs(b->vz);
		}
	}

	// Colisões das esferas no espaço 3D
	int n = (int)bubbles.size();
	for (int i = 0; i < n; i++) {
		for (int j = i + 1; j < n; j++) {
			Bubble & a = *bubbles[i];
			Bubble & b = *bubbles[j];
			float dx = b.x - a.x;
			float dy = b.y - a.y;
			float dz = b.z - a.z;
			float dist2 = dx * dx + dy * dy + dz * dz;
			float minD = a.r + b.r;

			if (dist2 >= minD * minD) continue;

			float dist = std::sqrt(dist2);
			if (dist < 0.001f) {
				dist = 0.001f;
				dx = 1;
				dy = 0;
				dz = 0;
			}
			float nx = dx / dist, ny = dy / dist, nz = dz / dist;

			float overlap = (minD - dist) * 0.5f;
			a.x -= nx * overlap;
			a.y -= ny * overlap;
			a.z -= nz * overlap;
			b.x += nx * overlap;
			b.y += ny * overlap;
			b.z += nz * overlap;

			float dvn = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny + (b.vz - a.vz) * nz;
			if (dvn < 0) {
				a.vx += dvn * nx;
				a.vy += dvn * ny;
				a.vz += dvn * nz;
				b.vx -= dvn * nx;
				b.vy -= dvn * ny;
				b.vz -= dvn * nz;
			}
		}
	}
}

void GalleryPhysics::triggerHotCold(std::vector<std::unique_ptr<Bubble>> & bubbles) {
	hotColdWarmIdx = hotColdColdIdx = -1;
	float maxWarm = -1e9f, minWarm = 1e9f;

	for (int i = 0; i < (int)bubbles.size(); i++) {
		if (bubbles[i]->isVideo) continue;
		float w = bubbles[i]->warmness;
		if (hotColdWarmIdx == -1 || w > maxWarm) {
			maxWarm = w;
			hotColdWarmIdx = i;
		}
		if (hotColdColdIdx == -1 || w < minWarm) {
			minWarm = w;
			hotColdColdIdx = i;
		}
	}
	if (hotColdWarmIdx == -1) return;

	hotColdActive = true;
	hotColdTimer = HOTCOLD_DURATION;
	hotColdPopupText = "Warm ^   |   Cold v";
	hotColdPopupTimer = HOTCOLD_POPUP_DURATION;

	bubbles[hotColdWarmIdx]->vx = 0;
	bubbles[hotColdWarmIdx]->vy = -HOTCOLD_SPEED;
	if (hotColdColdIdx != hotColdWarmIdx) {
		bubbles[hotColdColdIdx]->vx = 0;
		bubbles[hotColdColdIdx]->vy = HOTCOLD_SPEED;
	}
}

void GalleryPhysics::applyHotColdForces(float dt, std::vector<std::unique_ptr<Bubble>> & bubbles) {
	auto steer = [&](Bubble & b, float targetVy) {
		b.vx += (0.0f - b.vx) * HOTCOLD_STEER * dt;
		b.vy += (targetVy - b.vy) * HOTCOLD_STEER * dt;
	};
	if (hotColdWarmIdx >= 0 && hotColdWarmIdx < (int)bubbles.size())
		steer(*bubbles[hotColdWarmIdx], -HOTCOLD_SPEED);
	if (hotColdColdIdx >= 0 && hotColdColdIdx < (int)bubbles.size() && hotColdColdIdx != hotColdWarmIdx)
		steer(*bubbles[hotColdColdIdx], HOTCOLD_SPEED);
}

void GalleryPhysics::enterReorganizeMode(std::vector<std::unique_ptr<Bubble>> & bubbles,
	float canvasW, float canvasH) {
	std::vector<Bubble *> imgs;
	for (auto & b : bubbles)
		if (!b->isVideo) imgs.push_back(b.get());
	if (imgs.empty()) return;

	poleLowX = canvasW * 0.15f;
	poleLowY = canvasH * 0.5f;
	poleHighX = canvasW * 0.85f;
	poleHighY = canvasH * 0.5f;

	std::vector<float> vals;
	vals.reserve(imgs.size());
	for (Bubble * b : imgs)
		vals.push_back(FeatureExtractor::getFeatureValue(*b, reorganizeParamIdx));

	std::vector<float> sorted = vals;
	std::sort(sorted.begin(), sorted.end());
	float median = sorted[sorted.size() / 2];

	for (int i = 0; i < (int)imgs.size(); i++) {
		bool goHigh = vals[i] >= median;
		imgs[i]->reorgTargetX = goHigh ? poleHighX : poleLowX;
		imgs[i]->reorgTargetY = goHigh ? poleHighY : poleLowY;
		imgs[i]->reorgTargetZ = 0; // Traz as bolhas para perto do ecrã para serem fáceis de ver
	}

	reorganizeTimer = REORG_DURATION;
}

void GalleryPhysics::applyReorganizeForces(float dt, std::vector<std::unique_ptr<Bubble>> & bubbles) {
	for (auto & b : bubbles) {
		if (b->isVideo) continue;
		float dx = b->reorgTargetX - b->x;
		float dy = b->reorgTargetY - b->y;
		float dz = b->reorgTargetZ - b->z;
		float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
		if (dist > 10.0f) {
			b->vx += (dx / dist) * REORG_FORCE * dt;
			b->vy += (dy / dist) * REORG_FORCE * dt;
			b->vz += (dz / dist) * REORG_FORCE * dt;
		}
	}
}

void GalleryPhysics::setReorganizeMode(bool active, std::vector<std::unique_ptr<Bubble>> & bubbles,
	float canvasW, float canvasH) {
	reorganizeMode = active;
	if (active)
		enterReorganizeMode(bubbles, canvasW, canvasH);
	else
		reorganizeTimer = 0.0f;
}

void GalleryPhysics::cycleReorgParam(int delta, std::vector<std::unique_ptr<Bubble>> & bubbles,
	float canvasW, float canvasH) {
	reorganizeParamIdx = (reorganizeParamIdx + delta + REORG_PARAM_COUNT) % REORG_PARAM_COUNT;
	enterReorganizeMode(bubbles, canvasW, canvasH);
}
