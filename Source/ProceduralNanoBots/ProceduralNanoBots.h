// Copyright (c) Victor Rivas Perez. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"

/**
 * Module-wide log category.
 *
 * Everything in this module logs here rather than to LogTemp. A dedicated category can be
 * filtered, re-verbosed at runtime ("Log LogProceduralNanoBots Verbose") or suppressed from
 * DefaultEngine.ini without touching unrelated engine output - none of which is possible
 * once messages are mixed into the shared LogTemp stream.
 */
DECLARE_LOG_CATEGORY_EXTERN(LogProceduralNanoBots, Log, All);
