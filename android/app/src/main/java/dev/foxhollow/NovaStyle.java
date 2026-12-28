package dev.foxhollow;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.TextView;

final class NovaStyle {
    static final int TEXT = 0xFFEEF7F5;
    static final int MUTED = 0xFFA9C8C4;
    static final int DARK = 0xFF061419;
    static final int AMBER = 0xFFFFB547;
    static final int TEAL = 0xFF7FE3D6;
    static final int SURFACE = 0xFF12333B;
    static final int OUTLINE = 0xFF5D8F8C;

    private NovaStyle() {}

    static int dp(Context context, float value) {
        return Math.round(value * context.getResources().getDisplayMetrics().density);
    }

    private static GradientDrawable shape(Context context, int color, int outline, float outlineWidth, float major, float minor) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        float a = dp(context, major);
        float b = dp(context, minor);
        shape.setCornerRadii(new float[] {a, a, b, b, a, a, b, b});
        if (outlineWidth > 0) shape.setStroke(dp(context, outlineWidth), outline);
        return shape;
    }

    static Drawable background(Context context, int color, int selected, int outline, float major, float minor) {
        float width = outline == 0 ? 0 : 1.5f;
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[] {android.R.attr.state_focused, android.R.attr.state_selected},
            shape(context, selected, 0xFFFFFFFF, 3, major, minor));
        states.addState(new int[] {android.R.attr.state_focused}, shape(context, color, 0xFFFFFFFF, 3, major, minor));
        states.addState(new int[] {android.R.attr.state_selected}, shape(context, selected, outline, width, major, minor));
        states.addState(new int[0], shape(context, color, outline, width, major, minor));
        return new RippleDrawable(ColorStateList.valueOf(0x40FFFFFF), states, shape(context, 0xFFFFFFFF, 0, 0, major, minor));
    }

    static void button(TextView view, int color, int text, int outline, float major, float minor) {
        view.setBackground(background(view.getContext(), color, TEAL, outline, major, minor));
        view.setTextColor(new ColorStateList(new int[][] {{android.R.attr.state_selected}, {}}, new int[] {DARK, text}));
        view.setGravity(Gravity.CENTER);
        view.setAllCaps(false);
        view.setStateListAnimator(null);
        view.setMinWidth(0);
        view.setMinimumWidth(0);
        view.setMinHeight(0);
        view.setMinimumHeight(0);
    }

    static void enable(View view, boolean enabled) {
        view.setEnabled(enabled);
        view.setAlpha(enabled ? 1f : .45f);
    }
}
