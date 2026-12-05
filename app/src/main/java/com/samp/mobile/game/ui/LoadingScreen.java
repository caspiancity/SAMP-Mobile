package com.samp.mobile.game.ui;

import android.animation.Animator;
import android.animation.AnimatorListenerAdapter;
import android.animation.ObjectAnimator;
import android.animation.PropertyValuesHolder;
import android.app.Activity;
import android.view.View;
import android.view.animation.AccelerateDecelerateInterpolator;
import android.widget.ImageView;
import android.widget.TextView;

import androidx.constraintlayout.widget.ConstraintLayout;

import com.samp.mobile.R;

public class LoadingScreen {

    private final Activity activity;
    private final ConstraintLayout mainLayout;
    private final ImageView logo;
    private final TextView title;
    private final TextView subtitle;
    private final View progress;
    private ObjectAnimator pulse;
    private ObjectAnimator glow;

    public LoadingScreen(Activity activity) {
        this.activity = activity;
        mainLayout = (ConstraintLayout) activity.getLayoutInflater()
                .inflate(R.layout.loadingscreen, null);
        activity.addContentView(mainLayout, new ConstraintLayout.LayoutParams(-1, -1));

        logo = mainLayout.findViewById(R.id.imageView3);
        title = mainLayout.findViewById(R.id.loading_title);
        subtitle = mainLayout.findViewById(R.id.loading_subtitle);
        progress = mainLayout.findViewById(R.id.progressBar2);

        mainLayout.setAlpha(0f);
        mainLayout.animate().alpha(1f).setDuration(320).start();

        pulse = ObjectAnimator.ofPropertyValuesHolder(
                logo,
                PropertyValuesHolder.ofFloat(View.SCALE_X, 1.0f, 1.07f),
                PropertyValuesHolder.ofFloat(View.SCALE_Y, 1.0f, 1.07f));
        pulse.setDuration(1050);
        pulse.setRepeatCount(ObjectAnimator.INFINITE);
        pulse.setRepeatMode(ObjectAnimator.REVERSE);
        pulse.setInterpolator(new AccelerateDecelerateInterpolator());
        pulse.start();

        glow = ObjectAnimator.ofFloat(logo, View.ALPHA, 0.72f, 1.0f);
        glow.setDuration(1050);
        glow.setRepeatCount(ObjectAnimator.INFINITE);
        glow.setRepeatMode(ObjectAnimator.REVERSE);
        glow.setInterpolator(new AccelerateDecelerateInterpolator());
        glow.start();
    }

    public void hide() {
        if (pulse != null) pulse.cancel();
        if (glow != null) glow.cancel();
        mainLayout.animate().alpha(0f).setDuration(260)
                .setListener(new AnimatorListenerAdapter() {
                    @Override public void onAnimationEnd(Animator animation) {
                        mainLayout.setVisibility(View.GONE);
                        mainLayout.setAlpha(1f);
                    }
                }).start();
    }
}
