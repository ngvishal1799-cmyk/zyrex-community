#pragma once
// ============================================================================
//  Silent aim / combat worker
//
//  Port of the reference kernel project (KernalExternal-Max / ff-india):
//    * Silent aim   - bullet hit vector rewrite only (camera is never touched),
//                     using the FF MAX offset profile.
//    * External Collider - Hip bone pointer swapped with the head bone pointer.
//    * No recoil    - zeroes weaponData+WeaponRecoil.
//    * Fast reload  - writes 1 to weaponData+NoReload.
//    * Speed boost  - scales currentGame+GameTimer->FixedDeltaTime (1x-5x).
//    * Fly          - rewrites the local player's transform Y (same chain as
//                     X86 movement) for no-gravity hover / 10 ft fly.
// ============================================================================

namespace SilentAim {

    void Start();
    void Stop();
    bool IsRunning();

    // True while a speed multiplier is written and still needs to be restored.
    bool NeedsRestore();

    // Live status for the on-screen debug line.
    //   1 = worker ticked, 2 = target found, 4 = local player firing,
    //   8 = weapon write succeeded.
    int DebugState();

} // namespace SilentAim
