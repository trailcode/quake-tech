# Runtime data

`test_world.pvsb` is a compiled CSG rooms world (leaf tree + RLE PVS). The app preloads it as `/worlds/test_world.pvsb` on WASM. Native tests write it (`WorldIo.RoundTripCsgRoomsWorld`). File -> Load world reads this file.
