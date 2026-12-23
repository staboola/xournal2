#include "SidebarFileTreePage.h"

#include <algorithm>     // for sort
#include <string>        // for string
#include <system_error>  // for error_code
#include <vector>        // for vector

#include <glib.h>  // for g_utf8_collate_key_for_filename, g_get_home_dir

#include "control/Control.h"            // for Control
#include "control/settings/Settings.h"  // for Settings
#include "model/Document.h"             // for Document
#include "util/PathUtil.h"              // for fromGFile, toGFile
#include "util/StringUtils.h"           // for char_cast
#include "util/gtk4_helper.h"           // for gtk_box_append, gtk_scrolled_window_new, ...
#include "util/i18n.h"                  // for _
#include "util/raii/CStringWrapper.h"   // for OwnedCString

namespace {
enum FileTreeColumn {
    COLUMN_ICON = 0,     // icon name (string)
    COLUMN_NAME,         // displayed name (string)
    COLUMN_PATH,         // full path in UTF-8 (string)
    COLUMN_IS_DIR,       // true for a folder (bool)
    COLUMN_PLACEHOLDER,  // true for the dummy child of a folder that is not read yet (bool)
    COLUMN_COUNT
};

constexpr auto FOLDER_ICON = "folder-symbolic";
constexpr auto DOCUMENT_ICON = "x-office-document-symbolic";

auto toUtf8(const fs::path& p) -> std::string { return std::string(char_cast(p.u8string())); }

auto fromUtf8(const char* s) -> fs::path { return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s))); }

/// Hidden and temporary files that the tree never shows (".git", "~$file.pptx", "~file.xopp")
auto isHiddenName(const std::string& name) -> bool {
    return name.empty() || name.front() == '.' || name.front() == '~';
}

struct Entry {
    fs::path path;
    std::string name;
    std::string sortKey;
    bool isDir;
};

/// Folders first, then documents. Inside each group, the order is natural ("L2" before "L10").
auto readFolder(const fs::path& folder) -> std::vector<Entry> {
    std::vector<Entry> entries;
    std::error_code ec;
    fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        return entries;
    }
    for (const auto& dirEntry: it) {
        std::error_code typeEc;
        const bool isDir = dirEntry.is_directory(typeEc);
        if (typeEc) {
            continue;
        }
        const auto& p = dirEntry.path();
        auto name = toUtf8(p.filename());
        if (isHiddenName(name)) {
            continue;
        }
        if (!isDir && !SidebarFileTreePage::isOpenableFile(p)) {
            continue;
        }
        auto key = xoj::util::OwnedCString::assumeOwnership(g_utf8_collate_key_for_filename(name.c_str(), -1));
        entries.push_back({p, std::move(name), std::string(key.get()), isDir});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.isDir != b.isDir) {
            return a.isDir;
        }
        return a.sortKey < b.sortKey;
    });
    return entries;
}
}  // namespace

SidebarFileTreePage::SidebarFileTreePage(Control* control): AbstractSidebarPage(control) {
    this->store = gtk_tree_store_new(COLUMN_COUNT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_BOOLEAN,
                                     G_TYPE_BOOLEAN);

    // Header: the root folder name, a "choose folder" button and a "refresh" button
    GtkWidget* header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_margin_start(header, 4);
    gtk_widget_set_margin_end(header, 4);
    gtk_widget_set_margin_top(header, 4);
    gtk_widget_set_margin_bottom(header, 4);

    this->rootLabel = gtk_label_new("");
    gtk_label_set_ellipsize(GTK_LABEL(this->rootLabel), PANGO_ELLIPSIZE_START);
    gtk_label_set_xalign(GTK_LABEL(this->rootLabel), 0.0f);
    gtk_widget_set_hexpand(this->rootLabel, true);
    gtk_box_append(GTK_BOX(header), this->rootLabel);

    GtkWidget* chooseButton = gtk_button_new_from_icon_name("folder-open-symbolic");
    gtk_widget_set_tooltip_text(chooseButton, _("Choose the folder to show"));
    g_signal_connect_swapped(chooseButton, "clicked",
                             G_CALLBACK(+[](SidebarFileTreePage* self) { self->showChooseFolderDialog(); }), this);
    gtk_box_append(GTK_BOX(header), chooseButton);

    GtkWidget* refreshButton = gtk_button_new_from_icon_name("view-refresh-symbolic");
    gtk_widget_set_tooltip_text(refreshButton, _("Read the folder again"));
    g_signal_connect_swapped(refreshButton, "clicked", G_CALLBACK(+[](SidebarFileTreePage* self) { self->refresh(); }),
                             this);
    gtk_box_append(GTK_BOX(header), refreshButton);

    // The tree
    this->treeView = gtk_tree_view_new_with_model(GTK_TREE_MODEL(this->store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(this->treeView), false);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(this->treeView), true);
    gtk_tree_view_set_search_column(GTK_TREE_VIEW(this->treeView), COLUMN_NAME);
    gtk_tree_view_set_tooltip_column(GTK_TREE_VIEW(this->treeView), COLUMN_PATH);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(this->treeView)), GTK_SELECTION_SINGLE);

    GtkTreeViewColumn* column = gtk_tree_view_column_new();
    gtk_tree_view_column_set_expand(column, true);
    GtkCellRenderer* iconRenderer = gtk_cell_renderer_pixbuf_new();
    gtk_tree_view_column_pack_start(column, iconRenderer, false);
    gtk_tree_view_column_set_attributes(column, iconRenderer, "icon-name", COLUMN_ICON, nullptr);
    auto* textRenderer = static_cast<GtkCellRenderer*>(
            g_object_new(GTK_TYPE_CELL_RENDERER_TEXT, "ellipsize", PANGO_ELLIPSIZE_END, nullptr));
    gtk_tree_view_column_pack_start(column, textRenderer, true);
    gtk_tree_view_column_set_attributes(column, textRenderer, "text", COLUMN_NAME, nullptr);
    gtk_tree_view_append_column(GTK_TREE_VIEW(this->treeView), column);

    g_signal_connect(this->treeView, "row-activated", G_CALLBACK(onRowActivated), this);
    g_signal_connect(this->treeView, "test-expand-row", G_CALLBACK(onTestExpandRow), this);

    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), this->treeView);
    gtk_widget_set_vexpand(scroll, true);

    this->box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    g_object_ref_sink(this->box);
    gtk_box_append(GTK_BOX(this->box), header);
    gtk_box_append(GTK_BOX(this->box), scroll);
    gtk_widget_show_all(this->box);

    // Start folder: the saved root, else the last folder a file was opened from, else the home folder
    const auto* settings = control->getSettings();
    fs::path start = settings->getFileTreeRoot();
    if (start.empty()) {
        start = settings->getLastOpenPath();
    }
    if (start.empty()) {
        start = fs::path(g_get_home_dir());
    }
    this->rootFolder = start;
    rebuildTree();

    registerListener(control);
}

SidebarFileTreePage::~SidebarFileTreePage() {
    g_object_unref(this->box);
    g_object_unref(this->store);
}

void SidebarFileTreePage::enableSidebar() {}

void SidebarFileTreePage::disableSidebar() {}

void SidebarFileTreePage::layout() {}

auto SidebarFileTreePage::getName() -> std::string { return _("Files"); }

auto SidebarFileTreePage::getIconName() -> std::string { return FOLDER_ICON; }

auto SidebarFileTreePage::hasData() -> bool { return true; }

auto SidebarFileTreePage::getWidget() -> GtkWidget* { return this->box; }

auto SidebarFileTreePage::isOpenableFile(const fs::path& file) -> bool {
    auto ext = toUtf8(file.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    return ext == ".xopp" || ext == ".xoj" || ext == ".pdf";
}

void SidebarFileTreePage::documentChanged(DocumentChangeType type) {
    if (type != DOCUMENT_CHANGE_COMPLETE) {
        return;
    }
    auto* doc = this->control->getDocument();
    doc->lock();
    auto file = doc->getFilepath();
    if (file.empty()) {
        file = doc->getPdfFilepath();
    }
    doc->unlock();
    if (!file.empty()) {
        revealFile(file);
    }
}

void SidebarFileTreePage::setRootFolder(const fs::path& folder) {
    this->rootFolder = folder;
    this->control->getSettings()->setFileTreeRoot(folder);
    rebuildTree();
}

void SidebarFileTreePage::refresh() {
    // Remember which folders are open, rebuild, then open them again
    std::vector<fs::path> expanded;
    gtk_tree_view_map_expanded_rows(
            GTK_TREE_VIEW(this->treeView),
            +[](GtkTreeView* view, GtkTreePath* path, gpointer data) {
                GtkTreeModel* model = gtk_tree_view_get_model(view);
                GtkTreeIter iter;
                if (gtk_tree_model_get_iter(model, &iter, path)) {
                    gchar* p = nullptr;
                    gtk_tree_model_get(model, &iter, COLUMN_PATH, &p, -1);
                    if (p) {
                        static_cast<std::vector<fs::path>*>(data)->push_back(fromUtf8(p));
                        g_free(p);
                    }
                }
            },
            &expanded);
    rebuildTree();
    for (const auto& folder: expanded) {
        revealFile(folder / "");
    }
}

void SidebarFileTreePage::rebuildTree() {
    gtk_tree_store_clear(this->store);
    auto name = toUtf8(this->rootFolder.filename().empty() ? this->rootFolder : this->rootFolder.filename());
    gtk_label_set_text(GTK_LABEL(this->rootLabel), name.c_str());
    gtk_widget_set_tooltip_text(this->rootLabel, toUtf8(this->rootFolder).c_str());
    fillFolder(this->rootFolder, nullptr);
}

void SidebarFileTreePage::fillFolder(const fs::path& folder, GtkTreeIter* parent) {
    for (const auto& entry: readFolder(folder)) {
        GtkTreeIter iter;
        gtk_tree_store_append(this->store, &iter, parent);
        gtk_tree_store_set(this->store, &iter, COLUMN_ICON, entry.isDir ? FOLDER_ICON : DOCUMENT_ICON, COLUMN_NAME,
                           entry.name.c_str(), COLUMN_PATH, toUtf8(entry.path).c_str(), COLUMN_IS_DIR, entry.isDir,
                           COLUMN_PLACEHOLDER, false, -1);
        if (entry.isDir) {
            // A dummy child makes the expander arrow show. The real children are read on expand.
            GtkTreeIter dummy;
            gtk_tree_store_append(this->store, &dummy, &iter);
            gtk_tree_store_set(this->store, &dummy, COLUMN_NAME, "", COLUMN_PATH, "", COLUMN_IS_DIR, false,
                               COLUMN_PLACEHOLDER, true, -1);
        }
    }
}

void SidebarFileTreePage::onTestExpandRow(GtkTreeView*, GtkTreeIter* iter, GtkTreePath*, SidebarFileTreePage* self) {
    auto* model = GTK_TREE_MODEL(self->store);
    GtkTreeIter child;
    if (!gtk_tree_model_iter_children(model, &child, iter)) {
        return;
    }
    gboolean placeholder = false;
    gtk_tree_model_get(model, &child, COLUMN_PLACEHOLDER, &placeholder, -1);
    if (!placeholder) {
        return;  // already read
    }
    // Add the real rows before the placeholder is removed. If the folder has no children for a moment,
    // GTK cancels the expansion and the first click does nothing. (GtkTreeStore iters stay valid.)
    gchar* p = nullptr;
    gtk_tree_model_get(model, iter, COLUMN_PATH, &p, -1);
    if (p) {
        self->fillFolder(fromUtf8(p), iter);
        g_free(p);
    }
    gtk_tree_store_remove(self->store, &child);
}

void SidebarFileTreePage::onRowActivated(GtkTreeView* view, GtkTreePath* path, GtkTreeViewColumn*,
                                         SidebarFileTreePage* self) {
    auto* model = GTK_TREE_MODEL(self->store);
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter(model, &iter, path)) {
        return;
    }
    gboolean isDir = false;
    gboolean placeholder = false;
    gchar* p = nullptr;
    gtk_tree_model_get(model, &iter, COLUMN_IS_DIR, &isDir, COLUMN_PLACEHOLDER, &placeholder, COLUMN_PATH, &p, -1);
    if (isDir) {
        if (gtk_tree_view_row_expanded(view, path)) {
            gtk_tree_view_collapse_row(view, path);
        } else {
            gtk_tree_view_expand_row(view, path, false);
        }
    } else if (!placeholder && p) {
        self->control->openFile(fromUtf8(p));
    }
    g_free(p);
}

void SidebarFileTreePage::revealFile(const fs::path& file) {
    const auto rel = file.lexically_normal().lexically_relative(this->rootFolder.lexically_normal());
    if (rel.empty() || *rel.begin() == "..") {
        return;  // not below the root folder
    }

    auto* model = GTK_TREE_MODEL(this->store);
    GtkTreeIter parent;
    bool hasParent = false;
    GtkTreeIter found;
    bool hasFound = false;

    for (const auto& part: rel) {
        const auto partName = toUtf8(part);
        if (partName.empty() || partName == ".") {
            continue;
        }
        if (hasFound) {
            // Open the folder found in the last step, which reads its children
            GtkTreePath* treePath = gtk_tree_model_get_path(model, &found);
            gtk_tree_view_expand_row(GTK_TREE_VIEW(this->treeView), treePath, false);
            gtk_tree_path_free(treePath);
            parent = found;
            hasParent = true;
        }
        hasFound = false;
        GtkTreeIter child;
        bool valid = gtk_tree_model_iter_children(model, &child, hasParent ? &parent : nullptr);
        while (valid) {
            gchar* name = nullptr;
            gtk_tree_model_get(model, &child, COLUMN_NAME, &name, -1);
            const bool match = name && partName == name;
            g_free(name);
            if (match) {
                found = child;
                hasFound = true;
                break;
            }
            valid = gtk_tree_model_iter_next(model, &child);
        }
        if (!hasFound) {
            return;  // the file is not in the tree (for example a new file): refresh shows it
        }
    }

    if (hasFound) {
        GtkTreePath* treePath = gtk_tree_model_get_path(model, &found);
        gboolean isDir = false;
        gtk_tree_model_get(model, &found, COLUMN_IS_DIR, &isDir, -1);
        if (isDir && file.filename().empty()) {
            // A folder to keep open (from refresh): expand it, do not select it
            gtk_tree_view_expand_row(GTK_TREE_VIEW(this->treeView), treePath, false);
        } else {
            gtk_tree_view_expand_to_path(GTK_TREE_VIEW(this->treeView), treePath);
            gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(this->treeView)), treePath);
            gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(this->treeView), treePath, nullptr, false, 0, 0);
        }
        gtk_tree_path_free(treePath);
    }
}

void SidebarFileTreePage::showChooseFolderDialog() {
    GtkWidget* dialog = gtk_file_chooser_dialog_new(_("Choose the folder to show"), this->control->getGtkWindow(),
                                                    GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, _("_Cancel"),
                                                    GTK_RESPONSE_CANCEL, _("_Select"), GTK_RESPONSE_ACCEPT, nullptr);
    gtk_window_set_modal(GTK_WINDOW(dialog), true);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), Util::toGFile(this->rootFolder).get(), nullptr);

    g_signal_connect(dialog, "response", G_CALLBACK(+[](GtkDialog* dlg, int response, SidebarFileTreePage* self) {
                         if (response == GTK_RESPONSE_ACCEPT) {
                             GFile* file = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dlg));
                             if (file) {
                                 self->setRootFolder(Util::fromGFile(file));
                                 g_object_unref(file);
                             }
                         }
                         gtk_window_destroy(GTK_WINDOW(dlg));
                     }),
                     this);
    gtk_window_present(GTK_WINDOW(dialog));
}
