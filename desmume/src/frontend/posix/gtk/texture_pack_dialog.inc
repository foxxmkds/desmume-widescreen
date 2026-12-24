// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../../texture_pack_settings.h"

namespace {

struct TexturePackDialogState
{
    GtkToggleButton *pack_check;
    GtkEntry *pack_entry;
    GtkToggleButton *dump_check;
    GtkEntry *dump_entry;
    GtkWidget *error_bar;
    GtkLabel *error_label;
    GtkLabel *loaded_value;
    GtkLabel *memory_value;
    GtkLabel *captured_value;
    GtkLabel *state_value;
    guint timer_id;
    bool destroyed;
};

struct TexturePackBrowseTarget
{
    GtkWindow *dialog;
    GtkEntry *entry;
    GtkToggleButton *enable;
    const char *title;
    gboolean create_folders;
};

void texture_pack_set_entry_utf8(GtkEntry *entry, const std::string &path)
{
    if (g_utf8_validate(path.c_str(), -1, nullptr))
    {
        gtk_entry_set_text(entry, path.c_str());
        return;
    }

    gchar *utf8 = g_filename_to_utf8(path.c_str(), -1, nullptr, nullptr, nullptr);
    if (utf8 != nullptr)
    {
        gtk_entry_set_text(entry, utf8);
        g_free(utf8);
    }
    else
    {
        gtk_entry_set_text(entry, "");
    }
}

void texture_pack_clear_error(GtkWidget *, gpointer user_data)
{
    GtkWidget *error_bar = static_cast<GtkWidget *>(user_data);
    if (error_bar != nullptr)
    {
        gtk_widget_hide(error_bar);
    }
}

gboolean texture_pack_refresh_stats(gpointer user_data)
{
    TexturePackDialogState *state = static_cast<TexturePackDialogState *>(user_data);
    if (state->destroyed)
    {
        state->timer_id = 0;
        return FALSE;
    }

    const nds_pack::Stats st = nds_pack::stats();
    gchar buf[128];

    g_snprintf(buf, sizeof(buf), "%" G_GSIZE_FORMAT, static_cast<gsize>(st.loaded));
    gtk_label_set_text(state->loaded_value, buf);

    const double resident_mib = static_cast<double>(st.residentBytes) / (1024.0 * 1024.0);
    g_snprintf(buf, sizeof(buf), "%.2f / 256 MiB", resident_mib);
    gtk_label_set_text(state->memory_value, buf);

    g_snprintf(buf, sizeof(buf), "%" G_GSIZE_FORMAT, static_cast<gsize>(st.captured));
    gtk_label_set_text(state->captured_value, buf);

    gtk_label_set_text(state->state_value, st.pending ? "Pending (next frame)" : "No pending changes");
    return TRUE;
}

void texture_pack_on_dialog_destroy(GtkWidget *, gpointer user_data)
{
    TexturePackDialogState *state = static_cast<TexturePackDialogState *>(user_data);
    state->destroyed = true;
    if (state->timer_id != 0)
    {
        g_source_remove(state->timer_id);
        state->timer_id = 0;
    }
}

void texture_pack_on_browse_clicked(GtkWidget *, gpointer user_data)
{
    TexturePackBrowseTarget *target = static_cast<TexturePackBrowseTarget *>(user_data);
    GtkWidget *chooser = gtk_file_chooser_dialog_new(
        target->title,
        target->dialog,
        GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "Cancel", GTK_RESPONSE_CANCEL,
        "Select", GTK_RESPONSE_ACCEPT,
        static_cast<const char *>(nullptr));
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(chooser), TRUE);
    gtk_file_chooser_set_create_folders(GTK_FILE_CHOOSER(chooser), target->create_folders);

    const gchar *current_utf8 = gtk_entry_get_text(target->entry);
    if (current_utf8 != nullptr && current_utf8[0] != '\0')
    {
        gchar *fs_path = g_filename_from_utf8(current_utf8, -1, nullptr, nullptr, nullptr);
        if (fs_path != nullptr)
        {
            if (g_file_test(fs_path, G_FILE_TEST_IS_DIR))
            {
                gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(chooser), fs_path);
            }
            else if (g_path_is_absolute(fs_path))
            {
                gchar *parent_dir = g_path_get_dirname(fs_path);
                if (parent_dir != nullptr)
                {
                    if (g_file_test(parent_dir, G_FILE_TEST_IS_DIR))
                    {
                        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(chooser), parent_dir);
                    }
                    g_free(parent_dir);
                }
            }
            g_free(fs_path);
        }
    }

    if (gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_ACCEPT)
    {
        gchar *selected_fs = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
        if (selected_fs != nullptr)
        {
            gchar *selected_utf8 = g_filename_to_utf8(selected_fs, -1, nullptr, nullptr, nullptr);
            if (selected_utf8 != nullptr)
            {
                gtk_entry_set_text(target->entry, selected_utf8);
                gtk_toggle_button_set_active(target->enable, TRUE);
                g_free(selected_utf8);
            }
            else if (g_utf8_validate(selected_fs, -1, nullptr))
            {
                gtk_entry_set_text(target->entry, selected_fs);
                gtk_toggle_button_set_active(target->enable, TRUE);
            }
            g_free(selected_fs);
        }
    }

    gtk_widget_destroy(chooser);
}

GtkWidget *texture_pack_make_stat_row(GtkGrid *grid, gint row, const char *caption)
{
    GtkWidget *caption_label = gtk_label_new(caption);
    gtk_widget_set_halign(caption_label, GTK_ALIGN_START);
    gtk_grid_attach(grid, caption_label, 0, row, 1, 1);

    GtkWidget *value_label = gtk_label_new("");
    gtk_widget_set_halign(value_label, GTK_ALIGN_START);
    gtk_widget_set_hexpand(value_label, TRUE);
    gtk_grid_attach(grid, value_label, 1, row, 1, 1);

    return value_label;
}

} // namespace

static void show_texture_pack_settings(GtkWindow *parent)
{
    GtkWidget *dialog = gtk_dialog_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "HD Texture Packs");
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 560, -1);
    if (parent != nullptr)
    {
        gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
        gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    }

    gtk_dialog_add_button(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL);
    GtkWidget *apply_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Apply / Reload", GTK_RESPONSE_APPLY);
    gtk_style_context_add_class(gtk_widget_get_style_context(apply_button), "suggested-action");
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_APPLY);

    GtkWidget *content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 12);
    gtk_box_pack_start(GTK_BOX(content_area), vbox, TRUE, TRUE, 0);

    GtkWidget *hint_label = gtk_label_new(
        "Use SoftRasterizer. Changes apply on the next rendered frame and last until you quit.");
    gtk_label_set_line_wrap(GTK_LABEL(hint_label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(hint_label), 64);
    gtk_label_set_justify(GTK_LABEL(hint_label), GTK_JUSTIFY_LEFT);
    gtk_widget_set_halign(hint_label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(hint_label), "dim-label");
    gtk_box_pack_start(GTK_BOX(vbox), hint_label, FALSE, FALSE, 0);

    GtkWidget *error_bar = gtk_info_bar_new();
    gtk_info_bar_set_message_type(GTK_INFO_BAR(error_bar), GTK_MESSAGE_ERROR);
    GtkWidget *error_label = gtk_label_new("");
    gtk_label_set_line_wrap(GTK_LABEL(error_label), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(error_label), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(error_label), 60);
    gtk_label_set_justify(GTK_LABEL(error_label), GTK_JUSTIFY_LEFT);
    gtk_label_set_selectable(GTK_LABEL(error_label), TRUE);
    gtk_widget_set_halign(error_label, GTK_ALIGN_START);
    GtkWidget *error_content = gtk_info_bar_get_content_area(GTK_INFO_BAR(error_bar));
    gtk_box_pack_start(GTK_BOX(error_content), error_label, TRUE, TRUE, 0);
    gtk_widget_show_all(error_content);
    gtk_widget_set_no_show_all(error_bar, TRUE);
    gtk_box_pack_start(GTK_BOX(vbox), error_bar, FALSE, FALSE, 0);

    GtkWidget *settings_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(settings_grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(settings_grid), 8);
    gtk_box_pack_start(GTK_BOX(vbox), settings_grid, FALSE, FALSE, 0);

    GtkWidget *pack_check = gtk_check_button_new_with_label("Enable texture pack");
    gtk_widget_set_halign(pack_check, GTK_ALIGN_START);
    GtkWidget *pack_entry = gtk_entry_new();
    gtk_widget_set_hexpand(pack_entry, TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(pack_entry), 36);
    gtk_entry_set_activates_default(GTK_ENTRY(pack_entry), TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(pack_entry), "Absolute path to texture pack directory");
    GtkWidget *pack_browse = gtk_button_new_with_label("Browse...");
    gtk_grid_attach(GTK_GRID(settings_grid), pack_check, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(settings_grid), pack_entry, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(settings_grid), pack_browse, 2, 0, 1, 1);

    GtkWidget *dump_check = gtk_check_button_new_with_label("Capture original textures");
    gtk_widget_set_halign(dump_check, GTK_ALIGN_START);
    GtkWidget *dump_entry = gtk_entry_new();
    gtk_widget_set_hexpand(dump_entry, TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(dump_entry), 36);
    gtk_entry_set_activates_default(GTK_ENTRY(dump_entry), TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(dump_entry), "Absolute path to capture output directory");
    GtkWidget *dump_browse = gtk_button_new_with_label("Browse...");
    gtk_grid_attach(GTK_GRID(settings_grid), dump_check, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(settings_grid), dump_entry, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(settings_grid), dump_browse, 2, 1, 1, 1);

    const nds_pack::Settings initial = nds_pack::settings();
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pack_check), initial.packEnabled ? TRUE : FALSE);
    texture_pack_set_entry_utf8(GTK_ENTRY(pack_entry), initial.packPath);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(dump_check), initial.dumpEnabled ? TRUE : FALSE);
    texture_pack_set_entry_utf8(GTK_ENTRY(dump_entry), initial.dumpPath);

    GtkWidget *stats_frame = gtk_frame_new("Live Stats");
    GtkWidget *stats_grid = gtk_grid_new();
    gtk_container_set_border_width(GTK_CONTAINER(stats_grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(stats_grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(stats_grid), 12);
    gtk_container_add(GTK_CONTAINER(stats_frame), stats_grid);
    gtk_box_pack_start(GTK_BOX(vbox), stats_frame, FALSE, FALSE, 0);

    GtkWidget *loaded_value = texture_pack_make_stat_row(GTK_GRID(stats_grid), 0, "Loaded textures:");
    GtkWidget *memory_value = texture_pack_make_stat_row(GTK_GRID(stats_grid), 1, "Memory usage:");
    GtkWidget *captured_value = texture_pack_make_stat_row(GTK_GRID(stats_grid), 2, "Saved captures:");
    GtkWidget *state_value = texture_pack_make_stat_row(GTK_GRID(stats_grid), 3, "State:");

    TexturePackDialogState state = {};
    state.pack_check = GTK_TOGGLE_BUTTON(pack_check);
    state.pack_entry = GTK_ENTRY(pack_entry);
    state.dump_check = GTK_TOGGLE_BUTTON(dump_check);
    state.dump_entry = GTK_ENTRY(dump_entry);
    state.error_bar = error_bar;
    state.error_label = GTK_LABEL(error_label);
    state.loaded_value = GTK_LABEL(loaded_value);
    state.memory_value = GTK_LABEL(memory_value);
    state.captured_value = GTK_LABEL(captured_value);
    state.state_value = GTK_LABEL(state_value);

    TexturePackBrowseTarget pack_target = {
        GTK_WINDOW(dialog),
        state.pack_entry, state.pack_check,
        "Select Texture Pack Directory",
        FALSE
    };
    TexturePackBrowseTarget dump_target = {
        GTK_WINDOW(dialog),
        state.dump_entry, state.dump_check,
        "Select Capture Output Directory",
        TRUE
    };

    g_signal_connect(pack_browse, "clicked", G_CALLBACK(texture_pack_on_browse_clicked), &pack_target);
    g_signal_connect(dump_browse, "clicked", G_CALLBACK(texture_pack_on_browse_clicked), &dump_target);
    g_signal_connect(pack_check, "toggled", G_CALLBACK(texture_pack_clear_error), error_bar);
    g_signal_connect(dump_check, "toggled", G_CALLBACK(texture_pack_clear_error), error_bar);
    g_signal_connect(pack_entry, "changed", G_CALLBACK(texture_pack_clear_error), error_bar);
    g_signal_connect(dump_entry, "changed", G_CALLBACK(texture_pack_clear_error), error_bar);
    g_signal_connect(dialog, "destroy", G_CALLBACK(texture_pack_on_dialog_destroy), &state);

    texture_pack_refresh_stats(&state);
    state.timer_id = g_timeout_add(250, texture_pack_refresh_stats, &state);

    gtk_widget_show_all(dialog);

    for (;;)
    {
        const gint response = gtk_dialog_run(GTK_DIALOG(dialog));
        if (response != GTK_RESPONSE_APPLY)
        {
            break;
        }

        nds_pack::Settings next;
        next.packEnabled = gtk_toggle_button_get_active(state.pack_check) != FALSE;
        next.dumpEnabled = gtk_toggle_button_get_active(state.dump_check) != FALSE;
        const gchar *pack_text = gtk_entry_get_text(state.pack_entry);
        const gchar *dump_text = gtk_entry_get_text(state.dump_entry);
        next.packPath = (pack_text != nullptr) ? pack_text : "";
        next.dumpPath = (dump_text != nullptr) ? dump_text : "";

        std::string error;
        if (nds_pack::apply(next, error))
        {
            break;
        }

        const char *msg = error.empty() ? "Invalid texture pack settings." : error.c_str();
        gtk_label_set_text(state.error_label, msg);
        gtk_widget_show(state.error_bar);
        texture_pack_refresh_stats(&state);
    }

    if (state.timer_id != 0)
    {
        g_source_remove(state.timer_id);
        state.timer_id = 0;
    }
    if (!state.destroyed)
    {
        gtk_widget_destroy(dialog);
    }
}
