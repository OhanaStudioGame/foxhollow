package dev.foxhollow;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.os.SystemClock;
import android.util.AttributeSet;
import android.view.View;

public final class NovaSceneView extends View {
    private static final float WIDTH = 892f;
    private static final float HEIGHT = 412f;
    private static final int NIGHT = 0xFF061419;
    private static final float[][] STARS = {
        {236, 78, .9f}, {402, 112, 1.4f}, {446, 300, .9f}, {520, 84, 1.1f}, {556, 352, 1.3f},
        {640, 72, 1f}, {780, 82, 1.5f}, {862, 150, 1f}, {848, 286, 1.2f}
    };
    private static final float[][] WARM_STARS = {{486, 190, 1.8f}, {830, 112, 2f}, {590, 130, 1.6f}};

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF bounds = new RectF();
    private final Path ship = new Path();
    private final Path shipKeel = new Path();
    private final Path shipWindow = new Path();
    private final Path trail = new Path();
    private final Shader trailShader = new LinearGradient(566, 0, 690, 0, 0xF27FE3D6, 0x007FE3D6, Shader.TileMode.CLAMP);
    private Bitmap backdrop;
    private Bitmap wallpaper;
    private Shader homeShade;
    private Shader topShade;
    private Shader panelShade;
    private boolean panel;

    public NovaSceneView(Context context, AttributeSet attributes) {
        super(context, attributes);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        trail.moveTo(566, 158); trail.lineTo(690, 126); trail.lineTo(570, 164); trail.close();
        ship.moveTo(508, 176); ship.cubicTo(526, 156, 552, 148, 578, 152);
        ship.cubicTo(570, 160, 572, 166, 582, 172); ship.cubicTo(556, 180, 530, 182, 508, 176); ship.close();
        shipKeel.moveTo(508, 176); shipKeel.cubicTo(530, 182, 556, 180, 582, 172);
        shipKeel.cubicTo(574, 190, 560, 200, 540, 206); shipKeel.cubicTo(544, 194, 536, 184, 508, 176); shipKeel.close();
        shipWindow.moveTo(526, 170); shipWindow.cubicTo(534, 162, 545, 160, 554, 162);
        shipWindow.cubicTo(548, 169, 538, 172, 526, 170); shipWindow.close();
    }

    void setWallpaper(Bitmap bitmap) {
        wallpaper = bitmap;
        invalidate();
    }

    void setPanel(boolean value) {
        panel = value;
        invalidate();
    }

    @Override
    protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
        super.onSizeChanged(width, height, oldWidth, oldHeight);
        backdrop = null;
        if (width <= 0 || height <= 0) return;
        homeShade = new LinearGradient(0, 0, width, 0, new int[] {0xF2061419, 0xE0061419, 0x00061419},
            new float[] {0f, .46f, .7f}, Shader.TileMode.CLAMP);
        topShade = new LinearGradient(0, 0, 0, height, new int[] {0xF0061419, 0xCC061419, 0x00061419},
            new float[] {0f, .15f, .26f}, Shader.TileMode.CLAMP);
        panelShade = new LinearGradient(0, 0, width, 0, new int[] {0xF5061419, 0xEB061419, 0xC0061419},
            new float[] {0f, .7f, 1f}, Shader.TileMode.CLAMP);
        backdrop = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(backdrop);
        canvas.drawColor(NIGHT);
        place(canvas);
        drawBackdrop(canvas);
    }

    private void place(Canvas canvas) {
        float scale = Math.max(getWidth() / WIDTH, getHeight() / HEIGHT);
        canvas.translate(getWidth() - WIDTH * scale, (getHeight() - HEIGHT * scale) / 2f);
        canvas.scale(scale, scale);
    }

    private static void placePlanet(Canvas canvas) {
        canvas.translate(20, 22);
        canvas.scale(.92f, .92f);
    }

    private void fill(int color) {
        paint.setShader(null);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(color);
    }

    private void stroke(int color, float width) {
        paint.setShader(null);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeCap(Paint.Cap.ROUND);
        paint.setColor(color);
        paint.setStrokeWidth(width);
    }

    private void glow(Canvas canvas, float x, float y, float radiusX, float radiusY, int color) {
        canvas.save();
        canvas.translate(x, y);
        canvas.scale(radiusX, radiusY);
        fill(0xFFFFFFFF);
        paint.setShader(new RadialGradient(0, 0, 1, color, color & 0x00FFFFFF, Shader.TileMode.CLAMP));
        canvas.drawCircle(0, 0, 1, paint);
        canvas.restore();
        paint.setShader(null);
    }

    private void rings(Canvas canvas, boolean front) {
        canvas.save();
        canvas.rotate(-14, 706, 222);
        float start = front ? 0 : 180;
        bounds.set(516, 180, 896, 264);
        stroke(front ? 0xFF7FE3D6 : 0x737FE3D6, 7);
        canvas.drawArc(bounds, start, 180, false, paint);
        bounds.set(500, 172, 912, 272);
        stroke(front ? 0xFFFFD58A : 0x80FFD58A, 2);
        canvas.drawArc(bounds, start, 180, false, paint);
        canvas.restore();
    }

    private void band(Canvas canvas, float left, float top, float middle, float right, int color, float width) {
        Path path = new Path();
        path.moveTo(left, top);
        path.quadTo((left + 836) / 2f, middle, 836, right);
        stroke(color, width);
        canvas.drawPath(path, paint);
    }

    private void drawBackdrop(Canvas canvas) {
        glow(canvas, 560, 120, 330, 190, 0xBF1F6F73);
        glow(canvas, 830, 350, 260, 170, 0x8CA34A2C);
        fill(0xFFEEF7F5);
        for (float[] star : STARS) canvas.drawCircle(star[0], star[1], star[2], paint);
        canvas.save();
        placePlanet(canvas);
        rings(canvas, false);
        fill(0xFFFFFFFF);
        paint.setShader(new RadialGradient(659, 163, 212, new int[] {0xFFFFD58A, 0xFFE8823F, 0xFF7A2F2A, 0xFF1C1420},
            new float[] {0f, .35f, .7f, 1f}, Shader.TileMode.CLAMP));
        canvas.drawCircle(706, 222, 118, paint);
        canvas.save();
        Path disc = new Path();
        disc.addCircle(706, 222, 117.5f, Path.Direction.CW);
        canvas.clipPath(disc);
        band(canvas, 580, 178, 206, 144, 0x59FFE3AD, 12);
        band(canvas, 580, 214, 246, 184, 0x805A1F22, 16);
        band(canvas, 590, 262, 290, 228, 0x38FFB547, 9);
        band(canvas, 610, 306, 322, 276, 0x8C2A1420, 18);
        canvas.restore();
        rings(canvas, true);
        canvas.restore();
        paint.setShader(null);
    }

    private void drawMoving(Canvas canvas, float seconds) {
        fill(0xFFFFD58A);
        paint.setAlpha((int)(255 * (.675f + .325f * Math.cos(seconds * Math.PI / 2))));
        for (float[] star : WARM_STARS) canvas.drawCircle(star[0], star[1], star[2], paint);
        placePlanet(canvas);
        canvas.save();
        canvas.rotate(seconds * 6 % 360, 706, 222);
        fill(0xFFB9D9D4);
        canvas.drawCircle(706, 62, 9, paint);
        fill(0xFF476A6B);
        canvas.drawCircle(709, 65, 7, paint);
        canvas.restore();
        float drift = (float)(.5 - .5 * Math.cos(seconds * 2 * Math.PI / 7));
        canvas.translate(-10 * drift, 7 * drift);
        fill(0xFFFFFFFF);
        paint.setShader(trailShader);
        canvas.drawPath(trail, paint);
        fill(0xFFEEF7F5);
        canvas.drawPath(ship, paint);
        fill(0xFF3AA79C);
        canvas.drawPath(shipKeel, paint);
        fill(0xFF12333B);
        canvas.drawPath(shipWindow, paint);
    }

    private void shade(Canvas canvas, Shader shader) {
        fill(0xFFFFFFFF);
        paint.setShader(shader);
        canvas.drawRect(0, 0, getWidth(), getHeight(), paint);
        paint.setShader(null);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (backdrop == null) return;
        paint.setShader(null);
        paint.setAlpha(255);
        if (wallpaper != null) {
            float scale = Math.max(getWidth() / (float)wallpaper.getWidth(), getHeight() / (float)wallpaper.getHeight());
            float width = wallpaper.getWidth() * scale;
            float height = wallpaper.getHeight() * scale;
            float left = (getWidth() - width) / 2f;
            float top = (getHeight() - height) * .2f;
            bounds.set(left, top, left + width, top + height);
            canvas.drawBitmap(wallpaper, null, bounds, paint);
            if (!panel) {
                shade(canvas, homeShade);
                shade(canvas, topShade);
            }
        } else {
            canvas.drawBitmap(backdrop, 0, 0, paint);
            boolean animated = ValueAnimator.areAnimatorsEnabled();
            canvas.save();
            place(canvas);
            drawMoving(canvas, animated ? SystemClock.uptimeMillis() % 420000L / 1000f : 0f);
            canvas.restore();
            if (animated && !panel && hasWindowFocus()) postInvalidateDelayed(33);
        }
        if (panel) shade(canvas, panelShade);
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) invalidate();
    }
}
