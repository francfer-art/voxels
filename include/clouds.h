#pragma once
#include "types.h"

// Volumetric voxel clouds in two layers:
//   - Low cumulus: thick blocks that stack into towers where density is high
//   - High stratus: a thin, faster, translucent sheet
// The cloud coverage changes slowly over time.

void  initClouds(void);
void  updateClouds(float deltaTime);
void  renderClouds(const Mat4* projection, const Mat4* view);
void  freeClouds(void);
float cloudCoverage(void);
void  setCloudCoverage(float coverage);   // Locks the cloud coverage (e.g. for screenshots)
