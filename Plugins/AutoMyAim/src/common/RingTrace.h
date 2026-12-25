// RingTrace.h - which parts of a ring on the ground can be drawn, shared by Auto
// My Aim and Pick My Loot (the two copies are identical). No ImGui and no host
// calls here, so the tests run it alone.
//
// The host answers WorldToScreen only for a point inside the game window, so a
// ring wider than the screen has hidden points: the visible arcs are still drawn.
#pragma once

namespace PfOverlay {

inline constexpr int kRingPoints = 96;

// The last visible point on the way from a visible angle to its hidden
// neighbour `step` away, so an arc ends at the screen edge and not up to one
// ring segment before it. Returns how many points it wrote (0 or 1).
template <class Point, class Project>
int RingEdge(Project& project, float visibleAngle, float step, Point& out) {
    int found = 0;
    float visible = 0.0f, hidden = 1.0f;
    for (int i = 0; i < 6; ++i) {
        const float middle = (visible + hidden) * 0.5f;
        Point p{};
        if (project(visibleAngle + step * middle, p)) {
            visible = middle;
            out = p;
            found = 1;
        } else {
            hidden = middle;
        }
    }
    return found;
}

// project(angle, Point&) -> bool: the ring's point at that angle, false when it
// is not on the screen. emit(const Point*, int count, bool closed): one line of
// at least two points; the whole ring comes as one closed line.
template <class Point, class Project, class Emit>
void TraceRing(Project&& project, Emit&& emit) {
    constexpr float kStep = 6.2831853f / static_cast<float>(kRingPoints);
    Point points[kRingPoints]{};
    bool visible[kRingPoints]{};
    int gap = -1;
    for (int i = 0; i < kRingPoints; ++i) {
        visible[i] = project(kStep * static_cast<float>(i), points[i]);
        if (!visible[i]) gap = i;
    }
    if (gap < 0) {
        emit(static_cast<const Point*>(points), kRingPoints, true);
        return;
    }
    // Once round from a hidden point back to it: every unbroken visible run is
    // one open line, also the one that crosses the first point.
    Point run[kRingPoints + 2]{};
    int n = 0;
    for (int k = 1; k <= kRingPoints; ++k) {
        const int i = (gap + k) % kRingPoints;
        const float angle = kStep * static_cast<float>(gap + k);
        if (visible[i]) {
            if (n == 0) n = RingEdge(project, angle, -kStep, run[0]);
            run[n++] = points[i];
        } else if (n > 0) {
            n += RingEdge(project, angle - kStep, kStep, run[n]);
            if (n >= 2) emit(static_cast<const Point*>(run), n, false);
            n = 0;
        }
    }
}

}  // namespace PfOverlay
