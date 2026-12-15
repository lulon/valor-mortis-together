# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture gate and quiet-log gate pass.
- M1 post-Tick hook installed at Engine vtable index 94; startup and repeated F7 captures run through the queue without crashing.
- `ActorData.Num=3423`; first capture `AttributeData.Num=120`, subsequent captures `AttributeData.Num=0`.

## Safety issue
- F8 queued TryLoadData + PostLoadActorData returned, then user observed falling through the level.
- Captured Transform layout/value is not validated. F8 restore calls are disabled in source pending transform analysis. Do not use the older restore build.
- Safety build hash `C6038E5EBE2C1DA43FDE3F2648BF60D234ED5A323C3D32C698D3B960B75581A6`.

## M1 remaining
- Resolver/object scanning and hook installation still run on worker, so all-UObject-on-game-thread requirement not complete.
- No versioned blob codec, transport, write-back, import/export, peer visuals, combat/world synchronization, or real-PC test.
