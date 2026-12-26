/* SPDX-License-Identifier: Apache-2.0 */
#ifndef PAEONIA_STAGE1_BOARD_H
#define PAEONIA_STAGE1_BOARD_H

/*
 * Board-facing names are compile-time inputs. Keep the original dijun values
 * as defaults so existing builds and tests remain reproducible. A jinghu build
 * can set these with -D without copying the PID1 router implementation.
 */
#ifndef PAEONIA_STAGE1_LABEL
#define PAEONIA_STAGE1_LABEL "dijun"
#endif

#ifndef PAEONIA_STAGE1_COMPAT_DIR
#define PAEONIA_STAGE1_COMPAT_DIR "/dijun-compat-v1"
#endif

#ifndef PAEONIA_STAGE1_MODULE_PROFILE
#define PAEONIA_STAGE1_MODULE_PROFILE "O1_dijun"
#endif

#ifndef PAEONIA_STAGE1_RECOVERY_MODE_NAME
#define PAEONIA_STAGE1_RECOVERY_MODE_NAME "dijun_recovery_mode"
#endif

#endif
