# Preliminary DeD Downed VR hooks

This change enables the existing DeD Downed engine hooks on Skyrim VR 1.4.15.0.
It does not change defeat rules, aftermath selection, Papyrus scripts, menus,
camera behavior, or animation alignment. SE/AE retains its existing indices.

## Vtable mapping

| Hook | SE/AE | VR |
|---|---:|---:|
| Actor::HandleHealthDamage | `0x104` | `0x106` |
| Actor::UpdateCombat | `0xE4` | `0xE6` |
| Actor::Update | `0xAD` | `0xAF` |
| Actor::CheckClampDamageModifier | `0x127` | `0x129` |
| Actor::DrinkPotion | `0x10F` | `0x111` |
| TESNPC::Activate | `0x37` | `0x37` |

The Actor pairs follow the explicit `RelocateVirtual` mappings in CommonLibVR's
`src/RE/A/Actor.cpp`. Activate retains its position before the VR-only virtual
additions. All nine VR vtable targets are checked before any vtable is modified;
the previous executable function remains the next link in each hook chain.
This memory check is a guard against invalid targets, not proof of ABI correctness.
Other VR runtime versions remain disabled.

## Limits

`DoDetect` and `DoesMagicHitApply` still have only SE/AE call-site offsets. They
are explicitly skipped on VR before resolving or writing those call sites.
Consequently, their detection suppression and magic-hit filtering are not enabled
on VR. The existing combat-retarget, damage-clamp, downed-state and scene handling
remain in use. The existing non-VR camera guards are retained; this is not a claim
of complete VR menu, controller, camera, or gameplay compatibility.

## Validation

The standalone slot/runtime regression checks do not require SKSE or CommonLib:

```sh
cmake -S dll-source-downed/tests -B /tmp/ded-hook-tests
cmake --build /tmp/ded-hook-tests
ctest --test-dir /tmp/ded-hook-tests --output-on-failure
```

The current branch needs an in-game test against the current upstream release.
Earlier local VR-hook builds were tested with different upstream revisions and
additional local fixes; those results do not establish that this branch works.
The source was built in a Windows Release NG harness and passed a DLL-load/export
check. Source comparison also confirmed that all existing `Plugin.cpp` code outside
`Arm()` and the VR guard in `CallHook()` is unchanged, apart from the new target
checker and header include. The repository's bundled DLL has not been replaced.

Suggested checks: confirm the module arms, test a lethal hit and subsequent downed
protection, recovery, scenes and save reload, then separately check combat
retargeting and spell damage given the two missing VR call-site hooks. Also smoke
test SE/AE to confirm the original hook paths still work.
