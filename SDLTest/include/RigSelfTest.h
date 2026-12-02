#pragma once

// ---------------------------------------------------------------------------
// RigSelfTest: TEMPORARY (rig step 1). Builds small rigs in code and checks the bone math, the
// animation sampling, the mixing and lookAt against values worked out by hand. Logs one line
// per failed check and a summary. Removed once the step has passed on both platforms.
// ---------------------------------------------------------------------------
class RigSelfTest
{
public:
    // true when every check passed
    static bool run();
};
