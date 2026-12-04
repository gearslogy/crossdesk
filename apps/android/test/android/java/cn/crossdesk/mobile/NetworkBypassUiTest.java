package cn.crossdesk.mobile;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Switch;
import androidx.test.core.app.ActivityScenario;
import org.junit.Test;
import java.lang.reflect.Method;
import static org.junit.Assert.*;

public class NetworkBypassUiTest {
    @Test public void settingsSwitchIsVisibleAndPersistent() {
        try (ActivityScenario<MainActivity> scenario = ActivityScenario.launch(MainActivity.class)) {
            scenario.onActivity(activity -> {
                SharedPreferences preferences = activity.getSharedPreferences("settings", Context.MODE_PRIVATE);
                preferences.edit().putBoolean(NetworkBypass.PREFERENCE, false).commit();
                try {
                    Method settings = MainActivity.class.getDeclaredMethod("settings");
                    settings.setAccessible(true);
                    settings.invoke(activity);
                } catch (Exception error) {
                    throw new AssertionError(error);
                }
                Switch toggle = findSwitch(activity.findViewById(android.R.id.content));
                assertNotNull("Bypass switch missing from settings", toggle);
                assertEquals(L10n.tr("不经过系统代理"), toggle.getContentDescription());
                assertFalse(toggle.isChecked());
                toggle.setChecked(true);
                assertTrue(preferences.getBoolean(NetworkBypass.PREFERENCE, false));
                toggle.setChecked(false);
                assertFalse(preferences.getBoolean(NetworkBypass.PREFERENCE, true));
            });
        }
    }

    private static Switch findSwitch(View view) {
        if (view instanceof Switch && String.valueOf(view.getContentDescription()).equals(L10n.tr("不经过系统代理")))
            return (Switch) view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); ++i) {
                Switch result = findSwitch(group.getChildAt(i));
                if (result != null) return result;
            }
        }
        return null;
    }
}
