// SPDX-License-Identifier: MIT
// Peanuts Native's PeanutArt (MIT), redrawn for Cherry Native (296): the same calls and the same 108-unit box, a cherry in place of the peanut.
package dev.peanuts.ui;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;

/**
 * The app's mark, drawn: a pair of cherries on their stems with a leaf. The front cherry cracks along a seam from its top (crackT 0 to 1), then its two
 * halves swing apart about its foot (54, 92) by deg and show the pit inside; the setup's end lets the halves fall (shellDrop) and then the pits (dropTop:
 * the back cherry's, dropBottom: the front one's). Coordinates are the drawable's 108 units; the caller scales. The calls are upstream's PeanutArt's, so
 * every screen that showed the peanut (the first-run setup, the start and prepare covers, About) shows the cherry.
 */
final class PeanutArt {
    /** The seam, top to foot, of the front cherry */
    static final float[] ZIG = {54, 46, 57, 54, 51, 62, 57, 70, 52, 78, 56, 85, 54, 92};
    private static final int RED = 0xFFE3132B, DEEP = 0xFF9E0B1C, SOFT = 0xFFFF5A6E, STEM = 0xFF5B3A1E, LEAF = 0xFF2E8B4E, PIT = 0xFFF3E2C7, FLESH = 0xFFFFB3BD;
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), line = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path stems = new Path(), leaf = new Path(), crack = new Path(), left = new Path(), right = new Path();
    private final RectF r = new RectF();

    PeanutArt() {
        line.setStyle(Paint.Style.STROKE);
        line.setStrokeCap(Paint.Cap.ROUND);
        line.setStrokeJoin(Paint.Join.ROUND);
        stems.moveTo(54, 50); stems.quadTo(56, 30, 66, 14);    // the front cherry's stem
        stems.moveTo(32, 58); stems.quadTo(44, 32, 66, 14);    // the back cherry's
        leaf.moveTo(66, 14); leaf.quadTo(86, 4, 96, 18); leaf.quadTo(80, 26, 66, 14); leaf.close();
        left.addRect(0, 0, 54, 108, Path.Direction.CW);
        right.addRect(54, 0, 108, 108, Path.Direction.CW);
    }

    void draw(Canvas c, float crackT, float swing, float deg, int alpha) { draw(c, crackT, swing, deg, alpha, 0, 0, 0); }

    /** The same, with the open cherry's halves falling away and the pits after them (the first-run setup's end, SetupPeanut); 0 in place, 1 gone below */
    void draw(Canvas c, float crackT, float swing, float deg, int alpha, float shellDrop, float dropTop, float dropBottom) {
        int layer = alpha < 255 ? c.saveLayerAlpha(0, 0, 108, 108, Math.max(0, alpha)) : -1;
        // stems and leaf
        line.setColor(STEM); line.setStrokeWidth(3.2f);
        c.drawPath(stems, line);
        fill.setColor(LEAF);
        c.drawPath(leaf, fill);
        // the back cherry, whole (its pit falls at the end once the front one is open)
        if (dropTop < 1) {
            c.save();
            c.translate(0, 30 * dropTop);
            int a = Math.round(255 * (1 - dropTop));
            ball(c, 32, 74, 18, a);
            c.restore();
        }
        if (swing <= 0) {   // the front cherry, whole, its seam running
            ball(c, 58, 76, 20, 255);
            if (crackT > 0) seam(c, crackT);
        } else {
            if (dropBottom < 1) {   // the pit inside, under the halves
                fill.setColor(PIT);
                fill.setAlpha(Math.round(255 * (1 - dropBottom) * Math.min(1f, swing * 2)));
                c.drawOval(51, 70 + 30 * dropBottom, 65, 86 + 30 * dropBottom, fill);
                fill.setAlpha(255);
            }
            if (shellDrop < 1) {
                half(c, left, -deg, shellDrop);
                half(c, right, deg, shellDrop);
            }
        }
        if (layer >= 0) c.restoreToCount(layer);
    }

    /** A cherry: the red ball, its darker lower side and a highlight */
    private void ball(Canvas c, float cx, float cy, float rad, int a) {
        fill.setColor(RED); fill.setAlpha(a);
        c.drawCircle(cx, cy, rad, fill);
        fill.setColor(DEEP); fill.setAlpha(Math.round(a * 0.55f));
        r.set(cx - rad, cy - rad * 0.2f, cx + rad, cy + rad);
        c.drawArc(r, 0, 180, false, fill);
        fill.setColor(SOFT); fill.setAlpha(Math.round(a * 0.85f));
        c.drawOval(cx - rad * 0.55f, cy - rad * 0.6f, cx - rad * 0.15f, cy - rad * 0.25f, fill);
        fill.setAlpha(255);
    }

    /** The seam down the front cherry, as far as crackT */
    private void seam(Canvas c, float crackT) {
        crack.reset();
        int n = ZIG.length / 2;
        float upto = crackT * (n - 1);
        crack.moveTo(ZIG[0], ZIG[1]);
        for (int i = 1; i < n && i - 1 < upto; i++) {
            float t = Math.min(1f, upto - (i - 1));
            float x = ZIG[2 * i - 2] + (ZIG[2 * i] - ZIG[2 * i - 2]) * t, y = ZIG[2 * i - 1] + (ZIG[2 * i + 1] - ZIG[2 * i - 1]) * t;
            crack.lineTo(x, y);
        }
        line.setColor(DEEP); line.setStrokeWidth(2.4f);
        c.drawPath(crack, line);
    }

    /** One half of the open cherry, turned about the foot and falling: the skin outside, the flesh on the cut */
    private void half(Canvas c, Path side, float d, float drop) {
        c.save();
        c.translate(0, 34 * drop);
        c.rotate(d, 54, 92);
        c.clipPath(side);
        int a = Math.round(255 * (1 - drop));
        ball(c, 58, 76, 20, a);
        fill.setColor(FLESH); fill.setAlpha(Math.round(a * 0.9f));
        c.drawRect(side == left ? 50 : 54, 58, side == left ? 54 : 58, 94, fill);
        fill.setAlpha(255);
        c.restore();
    }
}
