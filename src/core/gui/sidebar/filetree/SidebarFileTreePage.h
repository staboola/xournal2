/*
 * Xournal++
 *
 * Sidebar page that shows a folder as a tree of sub-folders and documents
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string

#include <gtk/gtk.h>  // for GtkWidget, GtkTreeIter, GtkTreeStore

#include "gui/sidebar/AbstractSidebarPage.h"  // for AbstractSidebarPage
#include "model/DocumentChangeType.h"         // for DocumentChangeType

#include "filesystem.h"  // for path

class Control;

/**
 * A sidebar page with a tree of folders and documents.
 *
 * The user selects one root folder. Sub-folders are read only when they are expanded, so a large
 * folder does not slow down the start of the application. A double click (or Enter) on a document
 * opens it. Only the file types that Xournal++ can open are shown.
 */
class SidebarFileTreePage: public AbstractSidebarPage {
public:
    explicit SidebarFileTreePage(Control* control);
    ~SidebarFileTreePage() override;

    SidebarFileTreePage(const SidebarFileTreePage&) = delete;
    SidebarFileTreePage& operator=(const SidebarFileTreePage&) = delete;

public:
    void enableSidebar() override;
    void disableSidebar() override;
    void layout() override;
    std::string getName() override;
    std::string getIconName() override;
    bool hasData() override;
    GtkWidget* getWidget() override;

    void documentChanged(DocumentChangeType type) override;

    /// Shows the given folder as the root of the tree, and saves it in the settings
    void setRootFolder(const fs::path& folder);

    /// Reads the root folder again from the disk, and keeps the expanded folders open
    void refresh();

    /// Returns true if the file has an extension that Xournal++ can open from the tree
    static bool isOpenableFile(const fs::path& file);

private:
    /// Clears the tree and fills the first level of the root folder
    void rebuildTree();

    /// Adds the entries of a folder below the given row (nullptr = top level)
    void fillFolder(const fs::path& folder, GtkTreeIter* parent);

    /// Expands the tree down to the given file and selects it, if the file is below the root folder
    void revealFile(const fs::path& file);

    void showChooseFolderDialog();

    static void onRowActivated(GtkTreeView* view, GtkTreePath* path, GtkTreeViewColumn* column,
                               SidebarFileTreePage* self);
    static void onTestExpandRow(GtkTreeView* view, GtkTreeIter* iter, GtkTreePath* path, SidebarFileTreePage* self);

private:
    fs::path rootFolder;

    GtkWidget* box = nullptr;
    GtkWidget* rootLabel = nullptr;
    GtkWidget* treeView = nullptr;
    GtkTreeStore* store = nullptr;
};
