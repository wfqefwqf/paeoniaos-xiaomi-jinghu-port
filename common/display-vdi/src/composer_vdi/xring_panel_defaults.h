/* SPDX-License-Identifier: Apache-2.0 */
#ifndef XRING_PANEL_DEFAULTS_H
#define XRING_PANEL_DEFAULTS_H

/* Internal display only, while DRM has not published a framebuffer size. */
#if defined(PAEONIA_BOARD_JINGHU)
#define XRING_PANEL_DEFAULT_WIDTH 3200
#define XRING_PANEL_DEFAULT_HEIGHT 2136
#else
#define XRING_PANEL_DEFAULT_WIDTH 1440
#define XRING_PANEL_DEFAULT_HEIGHT 3200
#endif

#endif
