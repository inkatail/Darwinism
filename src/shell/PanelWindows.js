// Windows that behave as panels of a faceless process, as on OS X. The
// classic About This Mac panel belongs to loginwindow there (AboutThisMac.nib
// lives in loginwindow.app and its window is an NSPanel with the Utility and
// NonactivatingPanel style bits), and loginwindow has no Dock icon, so such a
// window gets no Dock tile and is left out of the program switcher and the
// Force Quit list, exactly as that panel is on a Mac. [window] panel_app_ids
// and the menu bar goes on showing the program in front of it. [window] panel_app_ids
// in the desktop config names the app IDs whose windows behave that way.

.pragma library

// `config` is the desktop config (settings.config); `appId` a window's app ID.
function isPanel(config, appId) {
    if (appId === "") {
        return false
    }
    return (config.window?.panel_app_ids ?? []).includes(appId)
}
