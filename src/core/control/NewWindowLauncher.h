/*
 * Xournal++
 *
 * Start another Xournal++ window (as a separate process)
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string
#include <vector>  // for vector

#include <gtk/gtk.h>  // for GtkWindow

#include "filesystem.h"  // for path

namespace xoj {

/**
 * @brief The executable to start for a new instance: the AppImage if running from one, otherwise xournalpp-wrapper
 * (so the new instance also gets the crash dialog) or xournalpp from the folder of the current executable.
 */
fs::path getNewInstanceExecutable();

/**
 * @brief Start a new Xournal++ process with the given arguments, without waiting for it.
 * @param extraArgs Arguments to pass. File paths must be in GLib's filename encoding (see Util::GFilename)
 * @param parentForErrors The window an error message is shown on, if the process could not be started
 * @return true if the process was started
 */
bool launchNewInstance(const std::vector<std::string>& extraArgs, GtkWindow* parentForErrors);

}  // namespace xoj
