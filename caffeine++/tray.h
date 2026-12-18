#ifndef TRAY_H
#define TRAY_H

#include "args.h"

// Notification-area frontend.
// Creates a hidden window with a tray icon whose menu can enable, disable and exit the application
int runTray(const Options& options);

#endif // TRAY_H
