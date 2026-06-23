#pragma once

// Draw an animated vector weather icon for a WMO code centred at (cx, cy) with
// approximate radius r. `anim` is a monotonically increasing frame counter that
// drives the animations (rotating sun rays, falling rain/snow, cloud drift).
void iconDraw(int code, int is_day, float cx, float cy, float r, float anim);
