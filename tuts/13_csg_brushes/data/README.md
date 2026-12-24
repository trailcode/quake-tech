# Bundled compiled world

`test_world.pvsb` is the scripted CSG rooms world from `csg_scripted_rooms_world`, compiled and PVS-calculated. Native tests write it (`WorldIo.RoundTripCsgRoomsWorld`). WASM preloads it as `/worlds/test_world.pvsb` (File -> Load world).
