/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include "gtkcssprovider.h"
#include "gtkcssvalueprivate.h"

typedef struct {
  GtkCssValue *values[GTK_CSS_PROPERTY_N_PROPERTIES];
} GtkUIGvassRule;

void gtk_uigvass_install (GtkCssProvider *provider, gboolean dark);
void gtk_css_provider_add_native_rule (GtkCssProvider *provider,
                                       const char *selectors,
                                       GtkUIGvassRule *rule);
