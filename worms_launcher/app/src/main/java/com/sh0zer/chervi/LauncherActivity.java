package com.sh0zer.chervi;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.MenuItem;
import android.view.View;
import android.view.Window;
import android.widget.Button;
import android.widget.ImageView;
import android.widget.PopupMenu;
import android.widget.Toast;
import android.os.Build;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import android.content.SharedPreferences;
import android.system.Os;
import android.widget.Switch;


import org.libsdl.app.SDLActivity;

public class LauncherActivity extends Activity {
    private static final int REQUEST_PERMISSION = 1001;
    private static final int REQUEST_MANAGE_STORAGE = 1002;
    private WifiManager.MulticastLock multicastLock;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        // A device with no Vulkan cannot start the game's GPU device (the
        // game falls back to software rendering where none starts). Say so
        // while a dialog still can; "open anyway" stays, because some
        // devices carry Vulkan without declaring the feature this check
        // reads, and the software path wants no warning either.
        try {
            PackageManager pm = getPackageManager();
            boolean vulkan = pm.hasSystemFeature("android.hardware.vulkan.level")
                    || pm.hasSystemFeature("android.hardware.vulkan.version");
            if (!vulkan) {
                new AlertDialog.Builder(this)
                        .setTitle("Нужен Vulkan")
                        .setMessage("Это устройство не сообщает о Vulkan, а игра рисуется только через него. "
                                + "Игра, скорее всего, остановится с ошибкой. Открыть всё равно?")
                        .setPositiveButton("Открыть всё равно", null)
                        .setNegativeButton("Выйти", (dialog, which) -> finish())
                        .show();
            }
        } catch (Throwable ignored) {
            // The package manager would not answer: let the game try.
        }

        // LAN games are found by multicast, which Wi-Fi drops without the
        // lock: hold it from here until this activity goes, which covers
        // the game playing over it.
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE);
        if (wifi != null) {
            multicastLock = wifi.createMulticastLock("wormhead-lan");
            multicastLock.setReferenceCounted(false);
            multicastLock.acquire();
        }
        
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            getWindow().getAttributes().layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                );
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            );
        }


        ImageView menuButton = findViewById(R.id.menuIcon);
        menuButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                showMenu();
            }
        });

        // Software rendering, chosen here and remembered: the native side
        // reads the env var before it starts. On = draw without Vulkan at
        // all; off = Vulkan where the device has it, software where not.
        final SharedPreferences preferences = getSharedPreferences("wormhead", MODE_PRIVATE);
        Switch softwareRender = findViewById(R.id.softwareRenderSwitch);
        softwareRender.setChecked(preferences.getBoolean("software_render", false));
        applySoftwareRenderEnv(softwareRender.isChecked());
        softwareRender.setOnCheckedChangeListener((buttonView, isChecked) -> {
            preferences.edit().putBoolean("software_render", isChecked).apply();
            applySoftwareRenderEnv(isChecked);
        });

        Button launchButton = findViewById(R.id.launchButton);
        launchButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View view) {
                startGame();
            }
        });

        checkAndRequestPermissions();

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            Window window = getWindow();
            window.getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            );
        }
    }

    private boolean hasStoragePermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return Environment.isExternalStorageManager();
        } else {
            return checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
                    && checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
        }
    }

    private void checkAndRequestPermissions() {
        if (hasStoragePermission()) {
            return;
        }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            try {
                Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                intent.setData(Uri.parse("package:" + getPackageName()));
                startActivityForResult(intent, REQUEST_MANAGE_STORAGE);
            } catch (Exception e) {
                Intent intent = new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION);
                startActivityForResult(intent, REQUEST_MANAGE_STORAGE);
            }
            Toast.makeText(this, "Please grant 'All Files Access'", Toast.LENGTH_LONG).show();
        } else {
            requestPermissions(
                new String[]{
                    Manifest.permission.READ_EXTERNAL_STORAGE,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE
                },
                REQUEST_PERMISSION
            );
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQUEST_PERMISSION) {
            if (grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
                Toast.makeText(this, "Permission granted", Toast.LENGTH_SHORT).show();
            } else {
                Toast.makeText(this, "No permissions", Toast.LENGTH_SHORT).show();
            }
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQUEST_MANAGE_STORAGE) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && Environment.isExternalStorageManager()) {
                Toast.makeText(this, "All Files Access granted", Toast.LENGTH_SHORT).show();
            } else {
                Toast.makeText(this, "All Files Access denied", Toast.LENGTH_SHORT).show();
            }
        }
    }

    // The software-rendering choice, for the native side to read before it
    // starts: env vars are process-wide, so the game activity inherits it.
    private void applySoftwareRenderEnv(boolean software) {
        try {
            Os.setenv("WORMHEAD_SOFTWARE_RENDER", software ? "1" : "0", true);
        } catch (Exception ignored) {
        }
    }

    public void startGame() {
        if (!hasStoragePermission()) {
            checkAndRequestPermissions();
            return;
        }

        applySoftwareRenderEnv(getSharedPreferences("wormhead", MODE_PRIVATE)
                .getBoolean("software_render", false));
        Intent intent = new Intent(LauncherActivity.this, SDLActivity.class);
        startActivity(intent);
    }

    void showMenu() {
        PopupMenu popupMenu = new PopupMenu(LauncherActivity.this, findViewById(R.id.menuIcon));
        popupMenu.getMenuInflater().inflate(R.menu.menu_main, popupMenu.getMenu());
        popupMenu.show();

        popupMenu.setOnMenuItemClickListener(new PopupMenu.OnMenuItemClickListener() {
            @Override
            public boolean onMenuItemClick(MenuItem item) {
                if (item.getItemId() == R.id.action_menu) {
                    new AlertDialog.Builder(LauncherActivity.this)
                            .setMessage(R.string.about_text)
                            .setTitle(R.string.action_about)
                            .create()
                            .show();
                    return true;
                }
                return false;
            }
        });
    }

    @Override
    protected void onDestroy() {
        if (multicastLock != null && multicastLock.isHeld()) {
            multicastLock.release();
        }
        super.onDestroy();
    }
}
