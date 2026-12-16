# Drive Perth · Foreshore visual review

The reference route follows the supplied DL Studio dashcam video from Plain Street to the western edge of the map. The [source notes](../references/ATTRIBUTION.md) identify the station, street and sedan photographs. The video informed the model and does not ship with the app. The native drive uses sunset or night lighting, while the dashcam shows a dry daytime drive. Match the shape, placement and scale of objects before comparing colour.

## Three comparison passes

1. Compared 31 route views and the 11 photographs in the map guide. Checked the cabin and the two station entrances separately. The first set exposed a left-pointing turn arrow, a tree at the edge of the red path, a cropped lantern at Perth Station and a Bell Tower drum that glowed like the spire. Corrected the signal, routed the path around surveyed trunks, separated the tower lighting by height and warmed the seat and door trim.
2. Matched 36 route views to the video. Added the crossing, Howard Street and three views near Elizabeth Quay Station. Changed the Narrows comparison to the underpass at 3,242 m and aligned the brewery and footbridge with the footage. Reviewed the same 11 landmark pairs. Corrected an overlap at the armrest, moved the Mint view clear of tree branches, cleared the bridge arch and varied the aggregate on the cycle path.
3. Rechecked all 47 pairs and close views of the cabin, junction, vegetation and entrances. Reviewed the warm deck lighting, copper sails and two sculptures at street level. A road clearance check using local ground height exposed a second inferred traffic lane through Chancery House. Routed traffic through a single clear lane and repeated the stills and driving tests. The original asphalt mesh extends beyond the usable lane here.

## Repeatable checks

Run `./scripts/test-foreshore.sh` on macOS to check the 4.85 km cruise, both lanes at Barrack Street, the jetty loop, 101 Howard Street positions, generated geometry, the steering rim, mirror surfaces and cabin motion. After [building the app](RENDER.md#drive-the-city), run `./build/perth drive proof` to write individual stills to `build/motor/`. The times below are approximate positions in the reference video. Several cameras look to the side to show details the dashcam passes obliquely.

| Reference | Stills | What to compare |
| --- | --- | --- |
| Sedan photographs | `cabin-console`, `cabin-wheel`, `cabin-passenger`, `cabin-driver`, `cabin-roof` | Right-hand seat, 371 mm steering wheel, door pulls, roof rail, mirrors and sightlines |
| 0:26–1:40 | `foreshore-227`, `barrack-grass`, `barrack-path` | Palms, turf, path edges and revetment |
| 2:00–2:13 | `barrack-stop`, `barrack-lanes`, `barrack-arcade`, `barrack-arrival` | Signal direction, crossing, lane guide, hotel entrance and sandstone |
| 2:46–3:13 | `barrack-howard`, `barrack-station`, `barrack-mobius`, `barrack-william` | Chamfered heritage entrance, canopy, granite loop and William Street |
| 4:39–6:20 | `foreshore-3242`, `foreshore-3900`, `foreshore-4022`, `foreshore-4690` | Bridge, brewery, overhead walk and river trees |
| [Photo guide](../references/photos.json) | `photo0-night`, `photo1-night`, `photo2` through `photo10`, `barrack-boobook` | Landmark profiles, entry details and lighting |

The cabin is an original sedan design. The radio and climate controls are decorative. Dimensions inferred from photos, the surrounding office facades, station interiors, skyline, scarp vegetation and street activity remain approximate. A faint repeating pattern is visible on parts of the red path at middle distance.
