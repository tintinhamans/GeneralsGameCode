# Match events

What each client tells the service about a match besides its result: who was removed, why, who voted, and when a desync happened. Until now these lines only reached the local log of each player.

The client side exists and is off. It turns on when the service config sets `telemetry.match_events` to `true`, which the service does once it takes the request below.

## Why

The service decides a match from the `won` flags of `PUT /api/v1/matches/:id/results/me`. When they tie or are missing it falls back to the time each player's connection to the service ended. That time is the service's own view. It does not know that a player was voted out, timed out for the others, or left through the menu, and a client that crashes sends no result at all.

Every client that is still in the match sees each removal on the same frame. With the events of all of them the service can say how a player left from the agreement of the others, without trusting one client.

## Request

`POST /api/v1/matches/:id/events`, signed in as a player of the match.

```json
{
  "events": [
    { "seq": 1, "type": "vote", "frame": 18220, "subject_user_id": 4411, "actor_user_id": 2093 },
    { "seq": 2, "type": "player_removed", "frame": 18220, "subject_user_id": 4411, "reason": "voted_out" },
    { "seq": 3, "type": "desync", "frame": 30417 }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `seq` | Counts from 1 to 128 per caller and match, in the order the caller saw the events. |
| `type` | `player_removed`, `vote`, `desync` or `local_api`. |
| `frame` | The logic frame of the caller when it recorded the event. The match runs at 60 frames a second. |
| `subject_user_id` | The removed player, or the player voted against. Absent for `desync`. |
| `actor_user_id` | The voter. Only with `vote`. |
| `reason` | Only with `player_removed`, see below. |
| `local_api` | Only with `local_api`, see below. |

The caller is the reporter. The body never names it.

### Reasons of a removal

| `reason` | What the reporting client saw |
| --- | --- |
| `left` | A leave command signed by the leaver: a quit or surrender through the menu, or a quit from the disconnect screen. |
| `voted_out` | Enough of the remaining players voted on the disconnect screen. |
| `connection_closed` | The link to the player closed, or another player passed on a leave notice and the player then went silent. |
| `timed_out` | The player sent nothing until the disconnect timeout ran out. |
| `removed_by_router` | The acting packet router ordered the removal and this client saw none of the above itself. |

A client reports one `player_removed` per player and match, the first it sees. A client also reports its own `left`.

### Local API use

A client reports one `local_api` event per match when a program read its local API (GenOnline/docs/local-api.md) during the match, or the client refused one. It carries no subject: it is about the caller. The counts start when the match loads and stop when the result is sent.

```json
{ "seq": 4, "type": "local_api", "frame": 36000, "local_api": {
    "player_s": 0, "observer_s": 1520, "max_readers": 1, "not_allowed": 2,
    "uses": { "local_api.match": 3, "local_api.stats": 9120, "local_api.events": 4410, "local_api.query": 37, "local_api.observe": 4 } } }
```

| Field | Meaning |
| --- | --- |
| `player_s` | Seconds with a reader connected while the caller played the match. The pipe then carries only what the caller sees. |
| `observer_s` | Seconds with a reader connected while the caller saw the whole map: an observer, or a player after defeat. |
| `max_readers` | The most readers connected at once, 0 to 4. |
| `not_allowed` | Requests and chat lines the client refused: a missing permission, a closed pipe, or a command the situation forbids. |
| `uses` | Per `local_api.*` permission that was used: the frames sent for a permission that streams frames (`match`, `stats`, `events`, `interest`, `camera.read`, `chat.read`, `lobby.read`), the requests or chat lines for the others (`query`, `camera.control`, `replay.control`, `observe`, `chat.send`, `lobby.control`). |

A reader that is connected for the whole match with the default feed shows about 10 `stats` frames per second of `observer_s`. A large `query` count with `observer_s` means a program pulled positions or player details while the caller saw the whole map.

## When the client sends

- A `player_removed` and a `desync` go out at once, with every event not sent before. The reporting client may crash or be removed before the match ends.
- Votes that removed nobody go out with the match result.
- A request is retried like the result. The client sends at most 128 events per match, of which at most 96 are votes.

## What the service must do

- Accept the request only from a player of the match, and only while the match is open or shortly after it ended.
- Keep one event per reporter, match and `seq`. A repeat of a stored `seq` is a success and changes nothing, so a retry is safe.
- Refuse a `subject_user_id` or `actor_user_id` that is not a player of the match, a `frame` below 0, an unknown `type` or `reason`, a `seq` outside 1 to 128, and more than 128 events per reporter and match.
- Refuse a `local_api` event without its `local_api` object, with a negative count, a `max_readers` above 4, or a `uses` key that is not a `local_api.*` permission.
- Answer `204`. The client reads no body.
- Set `telemetry.match_events` in the service config only when the endpoint is live. An older service answers 404, and a 404 from a GenOnline client on an `/api/v1/` path raises no CrowdSec alert, but the client would still send for nothing.

## How the service can use them

These are suggestions, the client does not depend on them.

- A player counts as having left on frame F for reason R when most of the other players report the same `player_removed` within a few frames of each other. Reports that disagree are worth a flag on the match, not a verdict.
- A player with no result and a `left` from the others quit. A player with no result and a `timed_out` or `connection_closed` from the others dropped or crashed. Today both look the same.
- A `voted_out` with the matching `vote` events shows who removed the player. A vote that no other client reports is a sign of a modified client.
- The `desync` frame of each reporter shows whether all players split at once or one player left the others.
- A `local_api` event shows who read live match data and in which role. `observer_s` with `stats`, `events`, `interest` or `query` uses is the full view of every player; with a streamed delay it is casting, without one it can feed a player. The client cannot see where a reader sends the data, so the event is evidence to weigh, not a verdict. A modified client can leave the event out.

## Not sent yet

- Rejected commands. The client drops commands that claim another player's slot, forged chat and run ahead values out of range, and logs them as `[SECURITY]`. A count per offending player belongs in this list as a fourth type.
- The players of a desync. The client knows the frame, not which players disagreed.
- Stalls and input delay changes. They explain a bad match, they do not decide one.
