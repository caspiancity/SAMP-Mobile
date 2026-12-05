package com.samp.mobile.game.ui;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Minimal black-and-white game intro shown before the game background music. */
public final class GameIntro {
    private final Activity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private FrameLayout overlay;
    private Runnable completion;
    private boolean finished;

    public GameIntro(Activity activity) {
        this.activity = activity;
    }

    public void show(Runnable onFinished) {
        if (finished || overlay != null || activity.isFinishing()) return;
        completion = onFinished;

        overlay = new FrameLayout(activity);
        overlay.setBackgroundColor(Color.BLACK);
        overlay.setClickable(true);
        overlay.setFocusable(true);
        overlay.setAlpha(0f);

        LinearLayout text = new LinearLayout(activity);
        text.setOrientation(LinearLayout.VERTICAL);
        text.setGravity(Gravity.CENTER);
        text.setPadding(dp(30), dp(24), dp(30), dp(24));

        TextView title = new TextView(activity);
        title.setText("OYUN PULSUZDUR!");
        title.setTextColor(Color.WHITE);
        title.setTextSize(25);
        title.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        title.setGravity(Gravity.CENTER);
        title.setAlpha(0f);

        TextView body = new TextView(activity);
        body.setText("Bu oyun tamamilə pulsuzdur. Əgər bu oyunu pul qarşılığında almısınızsa Aldadıldınız.");
        body.setTextColor(0xFFEAEAEA);
        body.setTextSize(16);
        body.setGravity(Gravity.CENTER);
        body.setLineSpacing(dp(5), 1.0f);
        body.setAlpha(0f);

        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        bp.topMargin = dp(18);
        text.addView(title, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        text.addView(body, bp);

        overlay.addView(text, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER));
        activity.addContentView(overlay, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));

        overlay.animate().alpha(1f).setDuration(650).withEndAction(() -> {
            if (overlay == null || finished) return;
            title.animate().alpha(1f).setDuration(650).start();
            body.animate().alpha(1f).setStartDelay(250).setDuration(750).start();
            handler.postDelayed(this::finish, 3600);
        }).start();
    }

    private void finish() {
        if (finished) return;
        finished = true;
        if (overlay == null) {
            complete();
            return;
        }
        FrameLayout current = overlay;
        overlay = null;
        current.animate().alpha(0f).setDuration(1000).withEndAction(() -> {
            try {
                if (current.getParent() instanceof android.view.ViewGroup) {
                    ((android.view.ViewGroup) current.getParent()).removeView(current);
                }
            } catch (Throwable ignored) { }
            complete();
        }).start();
    }

    private void complete() {
        Runnable done = completion;
        completion = null;
        if (done != null && !activity.isFinishing()) done.run();
    }

    public void cancel() {
        handler.removeCallbacksAndMessages(null);
        if (overlay != null) {
            try {
                if (overlay.getParent() instanceof android.view.ViewGroup) {
                    ((android.view.ViewGroup) overlay.getParent()).removeView(overlay);
                }
            } catch (Throwable ignored) { }
            overlay = null;
        }
        completion = null;
        finished = true;
    }

    private int dp(float value) {
        return Math.round(value * activity.getResources().getDisplayMetrics().density);
    }
}
