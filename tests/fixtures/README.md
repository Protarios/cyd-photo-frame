## Display color check

Upload RGB-Test.jpg and restart in landscape orientation. With Boot from cache
off and Bypass Optimization off, the frame should create a 320×240 cache file.
Read the patches from left to right with the letters upright.

| Row | Left | Center | Right |
| --- | --- | --- | --- |
| Top | Red (R) | Green (G) | Blue (B) |
| Bottom | White | Neutral gray | Black |

At y=110 and y=190, x=53,160,267 the bundled TJpg decoder produces
RGB565 bytes F8 00, 07 E0, 00 1F and FF FF, 84 10, 00 00 respectively.

For a direct JPEG comparison, enable Bypass Optimization, keep Boot from
cache off, and upload the same file with a new basename before restarting.
Existing cache entries are still read when optimization is bypassed.
