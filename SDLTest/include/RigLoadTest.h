#pragma once

// ---------------------------------------------------------------------------
// RigLoadTest: TEMPORARY (rig step 2). Loads rigs through ResourceGroup, in the background and
// synchronously, shares one between two groups, loads files that are missing or broken, and checks
// after each step that the rigs and their textures are there, or gone again. It blocks for a few
// milliseconds at startup (it waits for the background loads) and needs the sample files in
// Assets/rigs/test and the gem textures. Removed once the step has passed on both platforms.
// ---------------------------------------------------------------------------
class RigLoadTest
{
public:
    // true when every check passed
    static bool run();
};
