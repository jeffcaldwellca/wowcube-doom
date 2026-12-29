// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oct_app_version.h"
#include "oct_app_categories.h"
#define APP_VERSION_MAJOR 0
#define APP_VERSION_MINOR 1
#define APP_VERSION_PATCH 0
#define APP_VERSION OCT_APP_SEMVER(APP_VERSION_MAJOR, APP_VERSION_MINOR, APP_VERSION_PATCH)
#define APP_GUID1 0x91D4E7306FB82CA5ULL
#define APP_TITLE "Doom Cube"
#define APP_CATEGORIES (APP_CATEGORY_GAME)
#define APP_COLORS 0x00000000
#define APP_HAS_PROC_DRAW
#define APP_HAS_ON_SAVE_SYNCED
#include "app_save.h"
