# H2 unified book player

The H2 reader treats authored text as playable media rather than a separate
document utility. DoubleTalk is the first hardware-validation engine. OpenEVV
or ReLoq may later implement the same Talkbox API without changing book state,
bookmarks, controls or pronunciation-file location.

## Playback contract

- Audio tracks and textual spine items appear in one ordered publication list.
- The playback screen is used for both. Play/pause, volume, keypad lock and
  bookmark actions retain their ordinary Rockbox meanings.
- Keypad locking never pauses reading. Selective softlock may admit volume,
  play/pause and the status action while blocking navigation and menu actions.
- Bookmarks use the shared recent-bookmark list. Audio records playlist/track
  time; text records publication identity/revision, resource, anchor and decoded
  UTF-8 offset. A mixed-media publication may record both.
- EPUB is opened in place. ZIP members are streamed with the bounded archive
  reader; the original EPUB is not repeatedly extracted or rewritten.

## Repeated status action

Preserve the Poretsky WPS announcement-format model rather than hard-coding a
particular sequence. The user edits a short, case-insensitive token string;
full stops divide successive button presses, spaces insert pauses within one
announcement, and a gap of ten seconds resets to the first group. Existing
two-character tokens remain compatible:

- `Aa` through `Ag`: time, date and sleep timer;
- `Ba` through `Be`: elapsed, length and remaining time;
- `Ca` through `Cd`: current, total and remaining playlist items;
- `Da` through `Dd`: battery percentage or estimated minutes;
- `Sa` through `Sh`: spoken labels and connectives.

Book media extends this vocabulary without changing the old meanings. Proposed
`E` tokens expose publication title/current heading, current spine item,
publication progress, estimated time remaining and synthesis rate. Text time
remaining is derived from decoded text remaining and measured synthesis/playback
rate and must be described as estimated. A book's spine is the playlist for the
`C` tokens. The action remains permitted by selective keypad lock.

## Work that can be completed before H2 hardware

- EPUB container, OPF/spine, navigation-document and XHTML text adapters;
- publication-list and mixed-media state model;
- status-cycle state machine and deterministic host tests;
- serialized structured bookmarks and recent-bookmark integration;
- pronunciation TSV parsing and original-offset mapping;
- `erosqnative` cross-build, size reports and simulator tests.

Hardware is required to validate DoubleTalk throughput, PCM runway, button
ergonomics, lock policy, suspend/resume, battery cost and recovery installation.
