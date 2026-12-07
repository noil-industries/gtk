/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include "config.h"
#include "gtkuigvassprivate.h"

#include "gtkcssarrayvalueprivate.h"
#include "gtkcsscolorvalueprivate.h"
#include "gtkcsscornervalueprivate.h"
#include "gtkcssenumvalueprivate.h"
#include "gtkcssimagelinearprivate.h"
#include "gtkcssimagevalueprivate.h"
#include "gtkcssnumbervalueprivate.h"
#include "gtkcssinitialvalueprivate.h"
#include "gtkcssshadowsvalueprivate.h"
#include "gtkcssstringvalueprivate.h"

/* Build ordinary GTK style values so measurement, animation, invalidation
 * and rendering all see the same geometry and state-dependent colors. */
static GdkRGBA
rgba (guint32 rgb, float alpha)
{
  return (GdkRGBA) { ((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f,
                     (rgb & 255) / 255.f, alpha };
}

static GdkRGBA
opaque (guint32 rgb)
{
  return rgba (rgb, 1);
}

static GtkCssValue *
color (GdkRGBA c)
{
  return _gtk_css_color_value_new_literal (&c);
}

typedef struct {
  GdkRGBA color;
  double percent;
} Stop;

static GtkCssValue *
gradient (double angle, const Stop *stops, guint n)
{
  GtkCssImageLinear *image = g_object_new (GTK_TYPE_CSS_IMAGE_LINEAR, NULL);

  image->angle = _gtk_css_number_value_new (angle, GTK_CSS_DEG);

  for (guint i = 0; i < n; i++)
    {
      GtkCssImageLinearColorStop stop = { .color = color (stops[i].color),
                                         .offset = _gtk_css_number_value_new (stops[i].percent, GTK_CSS_PERCENT) };
      g_array_append_val (image->stops, stop);
    }
  return _gtk_css_image_value_new (GTK_CSS_IMAGE (image));
}

static GtkCssValue *
blend (double angle, GdkRGBA start, GdkRGBA end)
{
  return gradient (angle, (Stop[]) { { start, 0 }, { end, 100 } }, 2);
}

static GtkCssValue *
bands (double angle, GdkRGBA start, GdkRGBA middle, double at, GdkRGBA end)
{
  return gradient (angle, (Stop[]) { { start, 0 }, { middle, at }, { end, 100 } }, 3);
}

static GtkCssValue *
px (double n)
{
  return _gtk_css_number_value_new (n, GTK_CSS_PX);
}

static void
background (GtkUIGvassRule *r, GdkRGBA base, GtkCssValue *image)
{
  const guint reset[] = { GTK_CSS_PROPERTY_BACKGROUND_POSITION, GTK_CSS_PROPERTY_BACKGROUND_SIZE,
                          GTK_CSS_PROPERTY_BACKGROUND_REPEAT, GTK_CSS_PROPERTY_BACKGROUND_CLIP,
                          GTK_CSS_PROPERTY_BACKGROUND_ORIGIN };
  for (guint i = 0; i < G_N_ELEMENTS (reset); i++)
    r->values[reset[i]] = _gtk_css_initial_value_new ();
  r->values[GTK_CSS_PROPERTY_BACKGROUND_COLOR] = color (base);
  r->values[GTK_CSS_PROPERTY_BACKGROUND_IMAGE] = _gtk_css_array_value_new (image ? image : _gtk_css_image_value_new (NULL));
}

static void
corners (GtkUIGvassRule *r, double size, GtkCssUnit unit)
{
  const guint ids[] = { GTK_CSS_PROPERTY_BORDER_TOP_LEFT_RADIUS, GTK_CSS_PROPERTY_BORDER_TOP_RIGHT_RADIUS,
                        GTK_CSS_PROPERTY_BORDER_BOTTOM_LEFT_RADIUS, GTK_CSS_PROPERTY_BORDER_BOTTOM_RIGHT_RADIUS };
  for (guint i = 0; i < G_N_ELEMENTS (ids); i++)
    r->values[ids[i]] = _gtk_css_corner_value_new (_gtk_css_number_value_new (size, unit),
                                                   _gtk_css_number_value_new (size, unit));
}

static void
border (GtkUIGvassRule *r, double width, GdkRGBA edge)
{
  const guint widths[] = { GTK_CSS_PROPERTY_BORDER_TOP_WIDTH, GTK_CSS_PROPERTY_BORDER_RIGHT_WIDTH,
                           GTK_CSS_PROPERTY_BORDER_BOTTOM_WIDTH, GTK_CSS_PROPERTY_BORDER_LEFT_WIDTH };
  const guint styles[] = { GTK_CSS_PROPERTY_BORDER_TOP_STYLE, GTK_CSS_PROPERTY_BORDER_RIGHT_STYLE,
                           GTK_CSS_PROPERTY_BORDER_BOTTOM_STYLE, GTK_CSS_PROPERTY_BORDER_LEFT_STYLE };
  const guint colors[] = { GTK_CSS_PROPERTY_BORDER_TOP_COLOR, GTK_CSS_PROPERTY_BORDER_RIGHT_COLOR,
                           GTK_CSS_PROPERTY_BORDER_BOTTOM_COLOR, GTK_CSS_PROPERTY_BORDER_LEFT_COLOR };
  const guint reset[] = { GTK_CSS_PROPERTY_BORDER_IMAGE_SOURCE, GTK_CSS_PROPERTY_BORDER_IMAGE_SLICE,
                          GTK_CSS_PROPERTY_BORDER_IMAGE_WIDTH, GTK_CSS_PROPERTY_BORDER_IMAGE_REPEAT };
  for (guint i = 0; i < G_N_ELEMENTS (reset); i++)
    r->values[reset[i]] = _gtk_css_initial_value_new ();
  for (guint i = 0; i < G_N_ELEMENTS (widths); i++)
    {
      r->values[widths[i]] = px (width);
      r->values[styles[i]] = _gtk_css_border_style_value_new (width ? GTK_BORDER_STYLE_SOLID : GTK_BORDER_STYLE_NONE);
      r->values[colors[i]] = color (edge);
    }
}

static void
padding (GtkUIGvassRule *r, double vertical, double horizontal)
{
  r->values[GTK_CSS_PROPERTY_PADDING_TOP] = px (vertical);
  r->values[GTK_CSS_PROPERTY_PADDING_BOTTOM] = px (vertical);
  r->values[GTK_CSS_PROPERTY_PADDING_LEFT] = px (horizontal);
  r->values[GTK_CSS_PROPERTY_PADDING_RIGHT] = px (horizontal);
}

static void
minimum_size (GtkUIGvassRule *r, double size)
{
  r->values[GTK_CSS_PROPERTY_MIN_WIDTH] = px (size);
  r->values[GTK_CSS_PROPERTY_MIN_HEIGHT] = px (size);
}

void
gtk_uigvass_install (GtkCssProvider *provider, gboolean dark)
{
  GtkUIGvassRule rule = { 0 };
  GtkCssValue **v = rule.values;
  GdkRGBA clear = rgba (0, 0);
  GdkRGBA white = opaque (0xffffff);
  GdkRGBA ink = opaque (dark ? 0xfaf5ff : 0x241833);
  GdkRGBA reading = opaque (dark ? 0x261e35 : 0xf8f4fd);
  GdkRGBA top = dark ? rgba (0x3d2a59, .95) : rgba (0xf5ebff, .96);
  GdkRGBA base = dark ? rgba (0x221938, .95) : rgba (0xd8cfeb, .96);
  GdkRGBA control = opaque (dark ? 0x463259 : 0xf2eafa);
  GdkRGBA accent = opaque (dark ? 0x76508f : 0xdcc8ed);
  GdkRGBA focus = opaque (dark ? 0x6aeaff : 0x394ba5);
  GdkRGBA edge = ink;
  GtkCssValue *layers[2];

  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  background (&rule, clear, bands (124, top, base, 52, top));
  gtk_css_provider_add_native_rule (provider, "window.liquid-glass, dialog.liquid-glass, messagedialog.liquid-glass", &rule);

  layers[0] = gradient (174, (Stop[]) { { rgba (0xfcf5ff, .23), 0 },
                                        { rgba (0xffffff, .03), 35 }, { clear, 52 } }, 3);
  layers[1] = bands (116, accent, control, 43, top);
  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  v[GTK_CSS_PROPERTY_BACKGROUND_COLOR] = color (control);
  v[GTK_CSS_PROPERTY_BACKGROUND_IMAGE] = _gtk_css_array_value_new_from_array (layers, 2);
  border (&rule, 0, clear);
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { rgba (0xfff5ff, .32), 0, 1, 0, 0, TRUE }, { rgba (0x9a7db3, .35), 0, -1, 0, 0, TRUE } }, 2);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass toolbar", &rule);

  edge.alpha = .36;
  border (&rule, 1, edge);
  corners (&rule, 10, GTK_CSS_PX);
  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  background (&rule, clear, blend (154, control, base));
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { rgba (0xebd9ff, .18), 0, 1, 0, 0, TRUE } }, 1);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass button:not(.titlebutton)", &rule);

  background (&rule, clear, blend (153, accent, control));
  gtk_css_provider_add_native_rule (provider, ".liquid-glass button:not(.titlebutton):hover", &rule);

  background (&rule, accent, NULL);
  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { rgba (0x231239, .35), 0, 1, 3, 0, TRUE }, { rgba (0xf0daff, .35), 0, -1, 0, 0, TRUE } }, 2);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass button:not(.titlebutton):active, "
                                             ".liquid-glass button:not(.titlebutton):checked", &rule);

  edge.alpha = .63;
  v[GTK_CSS_PROPERTY_COLOR] = color (edge);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass button:not(.titlebutton):disabled", &rule);

  edge.alpha = .47;
  border (&rule, 1, edge);
  corners (&rule, 9, GTK_CSS_PX);
  background (&rule, reading, NULL);
  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass entry, .liquid-glass spinbutton", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (ink);
  v[GTK_CSS_PROPERTY_BACKGROUND_COLOR] = color (reading);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass textview text", &rule);

  v[GTK_CSS_PROPERTY_OUTLINE_COLOR] = color (focus);
  v[GTK_CSS_PROPERTY_OUTLINE_STYLE] = _gtk_css_border_style_value_new (GTK_BORDER_STYLE_SOLID);
  v[GTK_CSS_PROPERTY_OUTLINE_WIDTH] = px (2);
  v[GTK_CSS_PROPERTY_OUTLINE_OFFSET] = px (-2);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass button:not(.titlebutton):focus, "
                                             ".liquid-glass entry:focus, .liquid-glass scale:focus, "
                                             ".liquid-glass notebook:focus > header tab:checked, "
                                             ".liquid-glass checkbutton:focus, .liquid-glass radiobutton:focus", &rule);

  background (&rule, clear, bands (110, opaque (0x342a48), opaque (0x453657), 48, opaque (0x30283f)));
  padding (&rule, 5, 5);
  border (&rule, 0, clear);
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = _gtk_css_shadows_value_new_none ();
  gtk_css_provider_add_native_rule (provider, ".liquid-glass notebook > header", &rule);

  padding (&rule, 6, 12);
  v[GTK_CSS_PROPERTY_MARGIN_TOP] = px (1);
  v[GTK_CSS_PROPERTY_MARGIN_BOTTOM] = px (1);
  v[GTK_CSS_PROPERTY_MARGIN_LEFT] = px (2);
  v[GTK_CSS_PROPERTY_MARGIN_RIGHT] = px (2);
  corners (&rule, 13, GTK_CSS_PX);
  border (&rule, 0, clear);
  v[GTK_CSS_PROPERTY_COLOR] = color (opaque (0xe4daef));
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = _gtk_css_shadows_value_new_none ();
  gtk_css_provider_add_native_rule (provider, ".liquid-glass notebook > header > tabs > tab", &rule);

  background (&rule, opaque (0x504361), NULL);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass notebook > header > tabs > tab:hover", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (white);
  background (&rule, clear, blend (145, opaque (0x70548c), opaque (0x513c6c)));
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { rgba (0xffffff, .25), 0, 1, 0, 0, TRUE } }, 1);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass notebook > header.bottom > tabs > tab:checked, "
                                             ".liquid-glass notebook > header.left > tabs > tab:checked, "
                                             ".liquid-glass notebook > header.right > tabs > tab:checked", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (white);
  background (&rule, clear, blend (150, opaque (0x785590), opaque (0x553b78)));
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { focus, 0, 0, 0, 2, TRUE } }, 1);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass notebook > header.top > tabs > tab:checked", &rule);

  minimum_size (&rule, 6);
  border (&rule, 0, clear);
  corners (&rule, 8, GTK_CSS_PX);
  background (&rule, opaque (0x695580), NULL);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass scale trough", &rule);

  corners (&rule, 8, GTK_CSS_PX);
  background (&rule, clear, blend (120, opaque (0xdcb5ff), opaque (0xae7de1)));
  border (&rule, 0, clear);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass scale highlight", &rule);

  minimum_size (&rule, 18);
  corners (&rule, 50, GTK_CSS_PERCENT);
  border (&rule, 1, opaque (0xe3d5f1));
  background (&rule, clear, bands (150, opaque (0xecdaff), opaque (0xc998f0), 42, opaque (0xa47fd4)));
  v[GTK_CSS_PROPERTY_BOX_SHADOW] = gtk_css_shadows_value_new_for_uigvass (
      (GtkUIGvassShadow[]) { { rgba (0x140e20, .5), 0, 2, 3, 0, FALSE } }, 1);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass scale slider", &rule);

  padding (&rule, 4, 4);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass checkbutton, .liquid-glass radiobutton", &rule);

  minimum_size (&rule, 16);
  border (&rule, 1, opaque (0xb4a4c6));
  background (&rule, opaque (0x3a3148), NULL);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass checkbutton check, .liquid-glass radiobutton radio", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (white);
  background (&rule, opaque (0x75518f), NULL);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass checkbutton check:checked, .liquid-glass radiobutton radio:checked", &rule);

  border (&rule, 1, opaque (0x8c8096));
  background (&rule, opaque (0x544a60), NULL);
  gtk_css_provider_add_native_rule (provider, ".liquid-glass scale:disabled slider, .liquid-glass checkbutton:disabled check", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (opaque (dark ? 0xe2d1ee : 0x45334f));
  v[GTK_CSS_PROPERTY_FONT_FEATURE_SETTINGS] = _gtk_css_string_value_new ("tnum");
  gtk_css_provider_add_native_rule (provider, ".liquid-glass scale value", &rule);

  v[GTK_CSS_PROPERTY_COLOR] = color (opaque (0x231834));
  background (&rule, clear, blend (150, opaque (0xe9d4ff), opaque (0xbb8ce5)));
  gtk_css_provider_add_native_rule (provider, ".liquid-glass checkbutton check:checked", &rule);
}
