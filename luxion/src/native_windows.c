#include <stdio.h>
#include <string.h>
#include "native_windows.h"

#ifdef LUXION_HAVE_GTK4
#include <gtk/gtk.h>
#endif

typedef struct {
    const char *title;
    const char *message;
    int width;
    int height;
} WindowRequest;

static int set_error(char *error, size_t error_size, const char *message)
{
    if (error && error_size > 0)
        snprintf(error, error_size, "%s", message);
    return -1;
}

int native_windows_is_known(const char *name)
{
    return name && strcmp(name, "open_window") == 0;
}

#ifdef LUXION_HAVE_GTK4
static void activate_window(GtkApplication *application, gpointer user_data)
{
    const WindowRequest *request = user_data;
    GtkWidget *window;
    GtkWidget *label;

    window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(window), request->title);
    gtk_window_set_default_size(GTK_WINDOW(window),
                                request->width, request->height);

    label = gtk_label_new(request->message);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
    gtk_widget_set_halign(label, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_start(label, 24);
    gtk_widget_set_margin_end(label, 24);
    gtk_widget_set_margin_top(label, 24);
    gtk_widget_set_margin_bottom(label, 24);
    gtk_window_set_child(GTK_WINDOW(window), label);

    gtk_window_present(GTK_WINDOW(window));
}

static int run_window(const WindowRequest *request,
                      char *error, size_t error_size)
{
    GtkApplication *application;
    int status;

    application = gtk_application_new("org.luxion.runtime",
                                       G_APPLICATION_NON_UNIQUE);
    if (!application)
        return set_error(error, error_size,
                         "Could not initialize the GTK application");

    g_signal_connect(application, "activate",
                     G_CALLBACK(activate_window), (gpointer)request);
    status = g_application_run(G_APPLICATION(application), 0, NULL);
    g_object_unref(application);

    if (status != 0)
        return set_error(error, error_size,
                         "The GTK window application exited with an error");
    return 0;
}
#endif

int native_windows_call(const char *name,
                        const LuxionValue *arguments,
                        size_t argument_count,
                        LuxionValue *result,
                        char *error,
                        size_t error_size)
{
    WindowRequest request;

    if (error && error_size > 0)
        error[0] = '\0';
    if (!native_windows_is_known(name))
        return 1;
    if (!result)
        return set_error(error, error_size,
                         "Invalid result for native window function");
    if (argument_count != 4)
        return set_error(error, error_size,
                         "open_window expects exactly four arguments: title, message, width, height");
    if (!arguments)
        return set_error(error, error_size,
                         "Invalid arguments for open_window");
    if (arguments[0].type != LUXION_VALUE_STRING ||
        arguments[1].type != LUXION_VALUE_STRING)
        return set_error(error, error_size,
                         "open_window title and message must be strings");
    if (arguments[2].type != LUXION_VALUE_INTEGER ||
        arguments[3].type != LUXION_VALUE_INTEGER)
        return set_error(error, error_size,
                         "open_window width and height must be integers");
    if (arguments[2].as.integer < 1 || arguments[2].as.integer > 16384 ||
        arguments[3].as.integer < 1 || arguments[3].as.integer > 16384)
        return set_error(error, error_size,
                         "open_window dimensions must be between 1 and 16384 pixels");

    request.title = arguments[0].as.string;
    request.message = arguments[1].as.string;
    request.width = (int)arguments[2].as.integer;
    request.height = (int)arguments[3].as.integer;

#ifdef LUXION_HAVE_GTK4
    if (run_window(&request, error, error_size) < 0)
        return -1;
    luxion_value_set_integer(result, 0);
    return 0;
#else
    (void)request;
    return set_error(error, error_size,
                     "LUXION was built without GTK4 support; install GTK4 development files and pkgconf, then rebuild");
#endif
}
