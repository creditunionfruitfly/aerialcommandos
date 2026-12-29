# Hubbadah Games | Aerial Arcade Multiplayer Networking Specification

**Revision:** 1.0 · 29 December 2026  
**Target:** RaySynapse-powered browser arcade aerial game  
**Status:** Implementation proposal; no service account, deployment, or paid subscription has been created.  
**Principle:** Zero recurring hosting cost for the initial private-match release where possible; never assume unlimited free infrastructure.

## 1. Executive decision

Ship a **player-hosted, authoritative star network using WebRTC DataChannels** for the initial co-op and casual PvP release. The owner of a group creates a room and invites players with a short code or deep link. A suitable player's browser runs the headless match simulation alongside its local renderer. That peer is the match authority; the other browsers send controls and receive state snapshots in individual unicast connections.

Use a **Cloudflare Worker and SQLite-backed Durable Object (DO)** as a small room directory, membership coordinator, and signaling exchange. Direct game traffic must not traverse that service. Use STUN for discovery and short-lived TURN credentials as an optional, quota-controlled fallback. Build the game-side transport and authority interfaces so a standalone match server can replace the browser host later.

| Mode | Participants, including host | Authority | Network |
|---|---:|---|---|
| Private co-op | 1–16 | Elected browser host | WebRTC star |
| Casual versus | Up to 8 vs 8, 16 total | Elected browser host | WebRTC star |
| Ranked versus (future) | 8 vs 8 | Independent regional server | WSS initially; HTTP/3 WebTransport optional |
| Offline practice | 1 | Local simulation | No networking |

Casual results are not trustworthy ranked results. Browser owners can modify their software; encryption authenticates the connection, not the behavior of the game client. Keep the ranked mode, global ranked score submission, and any rewards gated until independent authority is implemented.

## 2. Topology and responsibilities

```text
                HTTPS / WSS control plane
       +----------------------------------------+
       | Worker + Room Durable Object           |
       | code lookup, membership, offer/answer, |
       | ICE exchange, epoch, optional TURN     |
       +----------------------------------------+
                     (no simulation)
                          |
                Browser OWNER / HOST
               +-----------------------+
               | Headless game state   |
               | input validation      |
               | snapshot encoder      |
               | RaySynapse local view |
               +-----------------------+
                 /     /    |    \    \
                /     /     |     \    \
       Guest 1 ... Guest 7 ... Guest 15
              WebRTC encrypted unicast
            (TURN only if direct fails)
```

* Group owner: controls lobby settings, invitation/roster and readiness; can appoint the host. Ownership is distinct from simulation authority.
* Network host: receives guest controls and publishes the canonical game state on fixed ticks. Prefer a foreground, stable desktop with adequate upload and low measured peer RTT; do not assign a mobile device automatically.
* Guests: perform local prediction, rendering and input capture; accept authoritative updates, not each other's state claims.
* Directory: atomically allocates slots and tracks the host ID, room mode, build/protocol revision, member IDs, connection state, epoch and expiry. It is not a match simulation server.
* TURN: relays only connections that need it. It forwards encrypted traffic; it does not provide game authority.

A 16-player full mesh requires 120 peer connections in total, with 15 on every client. Reject full mesh as the primary topology. The star needs at most 15 connections at the host and one at each guest. A 15-connection browser host is NOT yet a verified capacity; PeerJS documents browser degradation above a handful of concurrent peer connections. Qualify at 4, 8 and 16 players before increasing the shipped cap.

### Optional hierarchical star

Only if benchmarks warrant it, add two elected forwarding peers, each with a bounded subgroup. The host remains the only match authority, and forwarding peers relay its encoded snapshots and guest inputs, not their own interpretation of state. Identify origin, frame/tick, and epoch so duplicates and stale updates can be rejected. Authenticate authoritative messages end-to-end at the game protocol layer if relays are introduced (transport encryption alone is hop-by-hop on such a topology). This adds an extra hop, failure point and trust surface. Prefer direct links for latency-sensitive peers; relay mode is a tested fallback, never required for ranked play. If latency or capacity is inadequate, lower the room cap or choose independent host infrastructure.

## 3. Concrete technology stack

| Component | Primary choice | Alternative / future |
|---|---|---|
| Client | RaySynapse rendering; TypeScript browser network adapter; C++/Wasm game simulation if compatible with the project | Same protocol in native desktop build |
| Data plane | Native RTCPeerConnection and RTCDataChannel | WebTransport datagrams + streams to a dedicated HTTP/3 server, WSS fallback |
| Control plane | TypeScript Worker, one room DO per room, SQLite-backed storage | PeerJS Cloud or Trystero for an isolated proof of concept |
| Room assets | Existing authorized, HTTPS static publication; build via existing CI | Cloudflare Pages static hosting if needed |
| NAT traversal | STUN; ICE candidate negotiation | Cloudflare Realtime TURN with short-lived credentials |
| Guest identity | Random ephemeral player ID; room-scoped signed membership and reconnect tokens | Account authentication (e.g., Supabase Auth) only when persistent ranked accounts are needed |
| Storage | DO SQLite for lobby lifecycle and short-lived metadata | D1/Postgres for authoritative results later |
| Testing | Unit/protocol tests, browser integration, real-device and impaired-network sessions | Headless authority/load harness |

Do not use database change feeds, polling functions, or a general chat pub/sub relay for per-frame game state. A traditional HTTPS serverless function is suitable for room creation, join authorization and TURN credentials, not for a permanent real-time simulation loop. Keep the network API transport-independent and the deterministic simulation independent of the rendering clock. There is no need to fork or alter RaySynapse itself solely to add this layer; inspect the actual project baseline before selecting the adapter.

## 4. Room codes and group lifecycle

### User flow

1. **Create room:** choose private co-op or 8v8 casual, maximum capacity, region preference, access policy and display name. Generate an 8-character cryptographically random, case-insensitive human-readable code (avoid ambiguous glyphs). Allocate a separate opaque high-entropy canonical room ID; check uniqueness and retry collisions.
2. **Invite:** copy code or HTTPS URL containing the code. No mandatory player account for private rooms. A code is a convenience identifier, not sufficient authentication for a sensitive or publicly indexed room.
3. **Join:** normalize code; validate expiry, access policy, compatible build and capacity atomically. Issue short-lived per-member credentials and a roster slot. For private rooms optionally require an independent passphrase or owner approval. Rate-limit lookup and join attempts.
4. **Lobby:** roster, ready flags, latency indicators, team selection (8 slots each), host selection, leave/kick permissions, match settings; show whether each link is direct or relayed. Prevent a player from occupying two slots.
5. **Start:** lock roster for the initial match, assign match ID, epoch and common start tick; exchange verified compatible versions and baseline state. Late spectators and mid-match new joins are out of scope for v1.
6. **During play:** hold only lightweight lobby presence in the directory. Game traffic stays at the selected authority; signaling reconnects are independent. Stop the simulation on the host when nobody is playing.
7. **End:** display result and rematch options, reset ready flags, expire unused rooms. A casual result may be displayed locally, but cannot enter a ranked leaderboard.
8. **Disconnect:** reserve the member's slot for a short bounded grace period (start at 30 seconds). Rejoin with a scoped reconnect token and receive a new full snapshot. No duplicate avatar or score.

### Suggested control-plane contract

| Route or message | Purpose |
|---|---|
| POST /v1/rooms | Create room, canonical ID, code, membership token |
| POST /v1/rooms/{code}/join | Atomic slot allocation; return room ID, role and token |
| GET /v1/rooms/{id} | Authorized lobby information |
| WSS /v1/rooms/{id}/signal | Targeted offer/answer/ICE; readiness; host epoch; roster changes |
| POST /v1/rooms/{id}/turn | Optional scoped short-lived ICE/TURN credentials |
| POST /v1/rooms/{id}/leave | Idempotent membership release |
| POST /v1/rooms/{id}/reconnect | Validate reconnect and reclaim reserved slot |

The signal socket routes connection metadata to a named recipient only if both are current members. Reject stale epochs, unknown IDs, unrecognized messages, oversized payloads, excessive joins and mismatched protocol versions. Never allow a room code to expose arbitrary room metadata or permit moderation by itself. Check Origin and authentication for WSS; use TLS everywhere. Authenticate all host-control operations with the appropriate role.

Use DO persistence for room metadata, not high-rate position data. Use the hibernatable WebSocket API where compatible. Expire rooms with alarms or deliberate cleanup; persist enough to reconstruct lobby state after eviction. Stop ICE candidate exchange after connection establishment; optionally close signal sockets during stable gameplay and reconnect for new negotiation. Use sparse heartbeats only as required for lifecycle. Avoid per-tick or needless presence writes.

## 5. Data plane and responsiveness

Maintain one reliable and one unordered real-time data channel per direct connection:

| Channel | Configuration | Purpose |
|---|---|---|
| control | ordered, default reliable | Session hello, baseline, roster, match phase, confirmed game events, end state |
| realtime | ordered=false, maxRetransmits=0 | Sequenced control samples and disposable state snapshots |

These are RTCDataChannel settings, not raw UDP sockets. Use bounded messages; large transfers can impede other data channels sharing the same association. Never send game assets through these channels.

Initial design targets, subject to tuning:

- Fixed game simulation at 60 ticks/s; independent render pacing. Start with 20–30 input/snapshot messages per second, adapt rate under load. No frame-rate coupling.
- Per-packet version, room/match epoch, message type, sequence and simulation tick. Quantized binary state rather than large JSON per frame; enforce size and bounds.
- Host receives only permitted input samples, applies them to its canonical simulation, and sends a compact shared-state snapshot to each guest.
- Local predicted presentation responds immediately; correct the local prediction against the host acknowledgment. Interpolate remote entities between buffered snapshots; short bounded extrapolation only, then degrade gracefully on loss. Smooth visual corrections without making the renderer the source of truth.
- Include a small rolling window of recent inputs in realtime packets so ordinary loss can be tolerated; discard duplicate and obsolete input sequences. Use the reliable path for non-disposable game events. Periodic full baseline or keyframe prevents dependence on lost deltas.
- Keep send queues bounded: inspect RTCDataChannel.bufferedAmount, drop superseded realtime data rather than queueing stale snapshots; apply backpressure to reliable data. Set explicit input and message limits per member.
- Measure RTT, jitter, frame-to-frame state delay, loss/reordering, host CPU, simulation overruns, host upload, and direct/relay candidate pair. Do not use display frame rate as a substitute for network statistics.
- Pause or terminate safely if authority disappears or is backgrounded. Browser tabs can be suspended; a dedicated Web Worker does not guarantee immunity. Recover from the last approved checkpoint only if the match protocol provides a single new epoch and all participants agree to restart. For v1, clearly abort/restart a host-lost casual match; never silently produce competing authorities.

## 6. Registration and account checklist

**Minimum for a private proof of concept (no new paid account):** existing static HTTPS hosting + Trystero public signaling or the PeerJS Cloud service, direct-only WebRTC. These shared discovery services are not guaranteed production infrastructure. NAT-restricted participants may fail to connect until TURN is configured.

### Recommended release stack: one required provider account

| Owner/admin registration | Required? | What to create / verify |
|---|---|---|
| GitHub or existing authorized build host / itch.io | Reuse | Existing source repository and HTTPS game publishing destination; create only if not already present. Respect host terms and asset limits. No deployment without owner review. |
| [Cloudflare account](https://dash.cloudflare.com/sign-up) | Yes, recommended | Verify email, MFA, Workers Free plan and dashboard access. Register a workers.dev subdomain if needed. No paid DNS domain required for the signaling endpoint. |
| [Workers + Durable Objects](https://developers.cloudflare.com/durable-objects/get-started/) | Yes, same account | One Worker service and one SQLite Room DO class binding; use the current Wrangler configuration and migration/export format. First deploy provisions the binding. Verify Free-plan usage and deployment URL. |
| [Cloudflare Realtime TURN](https://developers.cloudflare.com/realtime/turn/) | Optional, same provider account | Check current activation, billing requirements and actual free allowance. Only enable with explicit approval if payment enrollment or paid usage is possible. Register a TURN key/credential issuer on the approved project, restricted to this service. |
| [OCI Always Free](https://www.oracle.com/cloud/free/) | Optional, future | Register solely if an independent authority becomes necessary. Check eligible region, current Always Free compute, capacity, idle reclaim, identity/payment verification, public networking and OS patching. No assumption of free capacity or latency. |
| [Firebase Spark](https://firebase.google.com/docs/database/usage/billing) or [Supabase Free](https://supabase.com/pricing) | Optional alternative, not both | Only if replacing the directory or adding persistent authenticated player profiles. Do not route gameplay through either database. |
| Vercel | Not recommended | WSS now supported with function-instance and duration constraints; Hobby is for non-commercial use. Production studio usage is not automatically eligible for free hosting. |

Developer account setup sequence:
- [ ] Use an owner-controlled studio email, MFA and recovery codes for each required provider; restrict developer access.
- [ ] Create a separate signaling project and development environment. Install Wrangler using Cloudflare's current guide; owner signs in with `npx wrangler login` in their own approved environment. Use local emulation before public deploy.
- [ ] Define SQLite Room DO binding (e.g., ROOM_DIRECTORY); limit Workers and DO to the free plan. Check quotas and availability before release.
- [ ] Configure public game URL/allowed origins, directory URL, supported protocol range and room expiration. No private API IDs or tokens in the front-end build.
- [ ] For TURN, enable only when approved; a protected Worker endpoint generates credentials of short lifetime for an authorized room member. Follow [Cloudflare TURN credential documentation](https://developers.cloudflare.com/realtime/turn/generate-credentials/). Keep provider key secret in server-side secret storage, never in JS, GitHub, chat, or the client CI artifact. Scope and rotate keys; rate-limit credential issuance.
- [ ] For CI, use narrowly scoped deployment credentials stored as secrets; do not use global API keys. Separate development and release. User approves public changes and any cost.
- [ ] Verify free limits, consent and live settings from dashboard, and run two actual remote browser joins before claiming setup complete.

Player requirements: current secure-context browser with WebRTC DataChannels and the game's required WebGPU compatibility; compatible build, invite code, usable network and sufficient device performance. Players do **not** sign up for a cloud account, procure a server, or disclose credentials. Provide a visible notice about possible peer IP exposure in direct P2P and an opt-in relay-only privacy option when relay budget permits; relay-only costs more. Do not collect unnecessary personal data.

## 7. Cost model and controls (USD; provider terms observed 29 Dec 2026)

| Service | Baseline allowance / constraint |
|---|---|
| Cloudflare Workers Free | 100,000 requests/day; shared with other Worker use; quota exhaustion handled explicitly |
| Cloudflare Durable Objects Free | 100,000 metered requests/day; 13,000 GB-seconds/day; SQLite only; storage limits apply. Incoming WebSocket messages metered at 20:1 for compute requests. |
| Cloudflare Realtime TURN | Published 1,000 GB/month shared Realtime SFU + TURN free allowance, then $0.05 per GB of eligible egress. Not a hard billing cap; confirm dashboard and current terms. |
| Firebase Realtime Database Spark | 100 simultaneous connections, 1 GB storage, 10 GB downloaded/month; no-charge plan limits can interrupt functionality. |
| Supabase Free | 200 concurrent Realtime connections, 2 million messages/month; project pause after inactivity. |
| Vercel Hobby | Non-commercial only; functions time out, with Hobby maximum 300 s. |
| Oracle Always Free | Capacity and idle-reclaim constraints; check current shape allocation, not a guaranteed permanent game-server entitlement. |

### Model the proposed P2P star

Assume a 512-byte aggregate snapshot, 30 snapshots/s sent to 15 guests:

- Host outbound payload = 512 × 30 × 15 = 230,400 bytes/s ≈ 1.84 Mbps (excluding headers, encryption, retransmissions and control messages).
- One hour ≈ 0.83 GB host outbound payload, borne by the host's network for direct links. If all links are relayed, eligible provider outbound traffic includes relayed payload in both directions; actual billing and overhead must be measured.
- If every guest were sending 20 input messages/s and snapshots were instead handled by an authoritative DO, 16 × 20 × 3,600 / 20 = 57,600 metered incoming request units/hour when all 16 players are clients. A 100k daily quota fits ~1.74 such room-hours, ignoring overhead, other traffic, CPU and duration allowances. Hence the zero-cost initial game data path is P2P, not a free-tier central service.

No silent upgrade, no auto-paid failover. Track connection types and relay usage; publish a relay feature flag and low-volume admission policy. Set provider spending limits where supported; separately implement application-side budget/credential issuance limits and a safety margin. A budget alert alone is not a hard spending cap, and short-lived credentials already issued may continue working briefly. If reliable billing bounds cannot be confirmed, leave TURN disabled and explain connection failure instead of introducing an unapproved charge. Quota exhaustion must degrade gracefully: existing direct sessions continue if viable; reject new joins or relay requests with an intelligible status.

## 8. Suggested repository layout and interfaces

```text
game/
  simulation/             # Pure, fixed-tick virtual arcade game state
  rendering/              # RaySynapse presentation adapter
  net/
    protocol/             # Versioned encode/decode, bounds, sequence helpers
    transport/            # WebRTC now; WSS/WebTransport adapters later
    authority/            # Browser-host and future independent server adapter
    sync/                 # Prediction, reconciliation, interpolation
    lobby/                # UI, invite code, session and reconnect
    telemetry/            # RTT, jitter, loss, bytes, direct/relay
services/
  room-directory/         # Worker, Room DO, optional credential issuer
tests/
  protocol/
  network/
  integration/
docs/
  MULTIPLAYER-NETWORKING.md
```

Prefer interfaces for sendControl, sendRealtime, receive, connect/close, room join/start/leave, authoritative tick, snapshot apply and transport metrics. Treat the path layout and exact language integration as proposals; inspect the repo before implementing anything. Keep server-specific rules isolated from the renderer. A future dedicated authority must run the same match logic without RaySynapse rendering or browser-only dependencies.

## 9. Staged implementation and acceptance

| Stage | Required demonstration |
|---|---|
| P0: Local two-player | Create/join by code; two independent browsers, stable realtime/control paths, compatible build, no public deployment required. |
| P1: Remote 1v1 / 4-player | Two separate networks; direct and, if approved, forced-relay cases; usable foreground play; validate expiration, replay/duplicates and reconnect. |
| P2: 8-player / 16 co-op | Scale in steps, same source build; prove host CPU, upload, GC and channel queues remain bounded. Compare direct star against relay subgroup only if needed. |
| P3: Casual 8v8 | Exactly 8 team slots each, room capacity enforced under concurrent joins, end/restart consistent for all members. No ranked attribution. |
| P4: Independent authority | Deploy only after owner approval; server-side state validation, reconnect/epoch handling, authoritative result storage, region strategy; evaluate WSS and optional QUIC transport under measured conditions. |

Initial performance acceptance targets (engineering targets, not promises):
- Regional round-trip network time ideally below 80 ms; play remains coherent in tests at 100–150 ms RTT.
- Test induced jitter of 10–40 ms and 1–3% loss, reordering, temporary connection outage, TURN-only and mixed direct/relay clients.
- For each 4/8/16-player session, report median and p95 RTT, snapshot age, tick execution time, render frame pacing separately, outgoing queue depths, total bandwidth, and host headroom. Target stable 60 Hz simulation at the chosen device tier; measure and lower capacity/update rate or move authority if it cannot sustain the budget.
- Test on recent Chrome, Firefox and Safari with compatible hardware (desktop plus representative mobile if supported); real devices on separate networks, not only local tabs. Simulated impairment is separate from actual device evidence.
- Test room guessing/rate-limit behavior, malicious oversized/junk/stale packets, concurrent joins, mismatched builds, reconnect tokens, owner departure, host backgrounding, provider quota and director outage. Never trust peer-claimed scores for ranked mode.
- Provide an offline option and clear network/host-loss messaging. No hidden cloud expenses.

**Go/no-go for 16-player launch:** a single foreground browser must demonstrate a complete full-cap match with measured acceptable latency and bounded resources on realistic networks. If it cannot, cap release at the verified size or use approved host infrastructure. Do not advertise full capacity based purely on local or synthetic results.

## 10. References (official documentation and maintainer sources)

- [RaySynapse repository](https://github.com/georgevibing/raysynapse)
- [MDN WebRTC connectivity](https://developer.mozilla.org/en-US/docs/Web/API/WebRTC_API/Connectivity)
- [MDN DataChannel creation options](https://developer.mozilla.org/en-US/docs/Web/API/RTCPeerConnection/createDataChannel)
- [MDN WebRTC data channel behavior](https://developer.mozilla.org/en-US/docs/Web/API/WebRTC_API/Using_data_channels)
- [MDN Page Visibility API](https://developer.mozilla.org/en-US/docs/Web/API/Page_Visibility_API)
- [MDN WebTransport API](https://developer.mozilla.org/en-US/docs/Web/API/WebTransport_API)
- [Trystero](https://github.com/dmotz/trystero) and [PeerJS FAQ](https://peerjs.com/client/faq)
- [Cloudflare Workers limits](https://developers.cloudflare.com/workers/platform/limits/)
- [Cloudflare Durable Objects pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/)
- [Cloudflare WebSocket hibernation](https://developers.cloudflare.com/durable-objects/best-practices/websockets/)
- [Cloudflare Realtime pricing](https://developers.cloudflare.com/realtime/sfu/platform/pricing/) and [TURN FAQ](https://developers.cloudflare.com/realtime/turn/faq/)
- [Firebase Realtime Database limits](https://firebase.google.com/docs/database/usage/limits)
- [Supabase pricing](https://supabase.com/pricing)
- [Vercel WebSockets](https://vercel.com/docs/functions/websockets), [functions limits](https://vercel.com/docs/functions/limitations), and [terms](https://vercel.com/legal/terms)
- [Oracle Always Free resources](https://docs.oracle.com/en-us/iaas/Content/FreeTier/freetier_topic-Always_Free_Resources.htm)

All provider quotas, eligibility, terms and billing mechanisms are subject to change. Recheck before account activation or deployment.

---

**Owner decision:** Recommend the no-new-account prototype first; then Cloudflare Free directory and direct WebRTC. Add approved TURN fallback only after verifying the billing boundary. Use the browser head for unranked rooms, and an independent authority for meaningful ranked competition.
