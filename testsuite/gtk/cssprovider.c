#include <gtk/gtk.h>

static void
assert_section_is_not_null (GtkCssProvider *provider,
                            GtkCssSection  *section,
                            const GError   *error,
                            gpointer        unused)
{
  g_assert (section != NULL);
}

static void
test_section_in_load_from_data (void)
{
  GtkCssProvider *provider;

  provider = gtk_css_provider_new ();
  g_signal_connect (provider, "parsing-error",
                    G_CALLBACK (assert_section_is_not_null), NULL);
  gtk_css_provider_load_from_data (provider, "random garbage goes here", -1, NULL);
  g_object_unref (provider);
}

static void
test_section_in_style_property (void)
{
  GtkCssProvider *provider;
  GtkWidgetClass *widget_class;
  GtkWidgetPath *path;
  GParamSpec *pspec;
  GValue value = G_VALUE_INIT;

  provider = gtk_css_provider_new ();
  g_signal_connect (provider, "parsing-error",
                    G_CALLBACK (assert_section_is_not_null), NULL);
  gtk_css_provider_load_from_data (provider, "* { -GtkWidget-interior-focus: random garbage goes here; }", -1, NULL);

  widget_class = g_type_class_ref (GTK_TYPE_WIDGET);
  pspec = gtk_widget_class_find_style_property (widget_class, "interior-focus");
  g_assert (pspec);
  path = gtk_widget_path_new ();
  gtk_widget_path_append_type (path, GTK_TYPE_WIDGET);

G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
  gtk_style_provider_get_style_property (GTK_STYLE_PROVIDER (provider), path, 0, pspec, &value);
G_GNUC_END_IGNORE_DEPRECATIONS;

  gtk_widget_path_unref (path);
  g_type_class_unref (widget_class);
  g_object_unref (provider);
}

static void
test_section_load_nonexisting_file (void)
{
  GtkCssProvider *provider;

  provider = gtk_css_provider_new ();
  g_signal_connect (provider, "parsing-error",
                    G_CALLBACK (assert_section_is_not_null), NULL);
  gtk_css_provider_load_from_path (provider, "this/path/does/absolutely/not/exist.css", NULL);
  g_object_unref (provider);
}

static void
assert_button_palette (GtkCssProvider *provider, const char *hex)
{
  GdkScreen *screen = gdk_screen_get_default ();
  GtkWidget *window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  GtkWidget *button = gtk_button_new ();
  GdkRGBA actual, expected;

  gtk_style_context_add_provider_for_screen (screen, GTK_STYLE_PROVIDER (provider),
                                             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  gtk_container_add (GTK_CONTAINER (window), button);
  gtk_style_context_get_color (gtk_widget_get_style_context (button),
                               gtk_widget_get_state_flags (button), &actual);
  gdk_rgba_parse (&expected, hex);
  g_assert_cmpfloat_with_epsilon (actual.red, expected.red, .00001);
  g_assert_cmpfloat_with_epsilon (actual.green, expected.green, .00001);
  g_assert_cmpfloat_with_epsilon (actual.blue, expected.blue, .00001);

  gtk_widget_destroy (window);
  gtk_style_context_remove_provider_for_screen (screen, GTK_STYLE_PROVIDER (provider));
}

static void
test_uigvass_palette (void)
{
  GtkCssProvider *provider = gtk_css_provider_new ();
  char *rules;

  gtk_css_provider_load_from_resource (provider, "/org/gtk/libgtk/theme/Adwaita/gtk.css");
  assert_button_palette (provider, "#241833");
  gtk_css_provider_load_from_resource (provider, "/org/gtk/libgtk/theme/Adwaita/gtk-dark.css");
  assert_button_palette (provider, "#faf5ff");
  gtk_css_provider_load_from_resource (provider, "/org/gtk/libgtk/theme/HighContrast/gtk.css");
  rules = gtk_css_provider_to_string (provider);
  g_assert_null (strstr (rules, ".liquid-glass"));
  g_free (rules);
  g_object_unref (provider);
}

int
main (int argc, char *argv[])
{
  gtk_init (NULL, NULL);
  g_test_init (&argc, &argv, NULL);

  g_test_add_func ("/cssprovider/section-in-load-from-data", test_section_in_load_from_data);
  g_test_add_func ("/cssprovider/section-in-style-property", test_section_in_style_property);
  g_test_add_func ("/cssprovider/load-nonexisting-file", test_section_load_nonexisting_file);

  g_test_add_func ("/cssprovider/uigvass-palette", test_uigvass_palette);

  return g_test_run ();
}
