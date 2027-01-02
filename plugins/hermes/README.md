# Hermes plugin

Hermes adds **Sparkles** for open-session activity and **Ask** for hold-to-talk conversations through
each selected profile's stock Gadget SDK gateway. It is the default plugin build.

| Sparkles | Ask | Working | Reply |
|---|---|---|---|
| ![Sea Sparkles scene](images/sparkles.png) | ![Ask idle state](images/ask-idle-helper.png) | ![Ask working state](images/ask-running.png) | ![Ask reply](images/ask-done.png) |

These are firmware host renders with scripted placeholder activity, names and replies, not photos.
Sparkles shows open/working sessions. It opens on **Deep**: sunlight falling through water with one bubble per open
session and nothing else in it. Their shapes, and the light in them, are measured from a reference clip of rising air
bubbles (a generated one, not a film): drop, lump, lens, dome, cap, helmet and bean. Each session has its own and
slowly changes form as it rises. While a session works its bubble is large: it comes out of the haze at the lower
left, passes the sun on its right and leaves over the top; while it is idle it is small and stays in the haze. Two
that come close press into each other: their skins join into one with a waist, and they go on together for some
seconds before they part. A thin dark line stays between them, as in the clip, so the sessions can still be counted,
and no more than three are ever in one. Tap a session's bubble and it grows for a moment; hold it and it follows your
finger, let go and it floats on. A session that starts to work swells too. Touch open water and bubbles of your own
come out, several at once, each of its own size and outline: a tap gives three to six, a held finger a steady stream,
a drag a trail. They rise and are gone a few seconds later. The other bubbles make room. The Sparkles tile on Home is
the page itself, edge to edge, with the same bubbles. Every Home tile is its service alone, large on a plain page,
with no name and no frame, only a word below it when it is not ready.
Swipe sideways for **Sea** (pictured): light on soft, powder blue water, one light per open session. A working session's is
large and flashes again and again, an idle one's is small and quiet. Hold a light and it grows and goes with your finger.
Touch open water and soft sparkles of your own come out the same way, each its own size and look (a round glow, an oval
one, an oval halo, a soft ring, a pale disc with a point in it, a star of four rays, one with four short rays between
them); they ride the waves, turn, twinkle and fade. On a session's own, in either style, a few smaller ones come out beside it while you hold it.
In Settings > Sparkles, tap what drives them: Hermes sessions (the default), Home
Assistant (with its plugin built; the sensor readings drive them) or Off. Off plays the water on its own.

**Ask** is Kotaro and one round mic. Hold the mic (or him) and talk: the lights of the page gather round him into one glow
that swells with your voice. Let go and he plays with the glowing point, your command, until the answer is there.
The lights, the caption's pill and the mic take the accent chosen in Settings > Device > Display, in Light and in Dark
(the working state above is in Blue).
On Home the Ask tile is the same Kotaro in the Helper's t-shirt, alive: he breathes, blinks and now and then does a small
trick, and after two minutes without a touch he lies down and sleeps.

| Swipe | Result |
|---|---|
| sideways | the next bot: Kotaro runs off that way, changes out of sight and runs in from the other side in its clothes |
| down from the top | a new chat with the same bot: the old one drops out of the page. In a chat longer than the page a drag further down reads back instead |

What a bot may do is set in **Settings**, not here. A hold counts after 400 ms and records 16 kHz PCM16; the turn goes
through the selected profile's stock SDK, which remains the sole voice listener.

## Install

Requirements: Python 3.11+, a reachable RFC1918 host, Hermes profiles, and an OIDC provider with
client credentials, RFC 8628 device authorization, explicit consent, userinfo names and groups.

Build the device with both Hermes tiles (or set the same provider in private `.env`):

```sh
PROVIDERS=hermes NO_FLASH=1 ./dev.sh
tools/flash.sh
```

Install and initialize the bridge from the repository checkout:

```sh
python3 -m venv ~/.local/share/waveshare-bridge/venv
~/.local/share/waveshare-bridge/venv/bin/pip install -e ./bridge
export PATH="$HOME/.local/share/waveshare-bridge/venv/bin:$PATH"
waveshare-bridge init --launchd --label local.waveshare-bridge  # macOS
```

On Linux omit `--launchd` and run the bridge from a user service. The initializer prompts without
echo for private values and creates a 0700 config directory with 0600 secrets. Register a separate
confidential dashboard client with exact `hermes.sessions.read` and `hermes.helper.command` scopes,
plus a public phone client with `openid profile groups`; the complete tested policy and schema are in
[SETUP.md](SETUP.md#1-register-the-oidc-clients).

Install the dashboard/session plugin and configure its exact issuer/JWKS checks:

```sh
waveshare-bridge plugin install \
  --issuer https://auth.example.com \
  --jwks-uri https://auth.example.com/jwks.json
hermes plugins enable waveshare-sessions
```

Create the intended profiles, print the pinned stock SDK changes, review them, then apply:

```sh
waveshare-bridge hermes sdk-setup \
  --bot helper=8775 --bot atlas=8776 --bot coding=8777
waveshare-bridge hermes sdk-setup \
  --bot helper=8775 --bot atlas=8776 --bot coding=8777 --apply
```

Keep the bridge bot list, SDK profile map and dashboard `command_profiles` aligned. Each SDK listener
must bind only `127.0.0.1`; do not add a second voice listener. Restart the selected profile gateways
and bridge after reviewing changes, then run `waveshare-bridge run` or the generated service.

The board shows every bot of the bridge's list (up to three). In **Settings > Ask** there is one row
per bot (with a single bot the Ask row opens its page). A bot's page has **Show on Ask** (at least one bot always stays), **Thinking** and **Model** (when the
bridge lists models for it); a pick applies from your next message. The choices are stored on the board, by
bot id. The Ask page itself holds only the round mic: hold it to talk; swipe down from the top for a new chat.

## Authorization and enrollment

Set `providers.hermes.sign_in.groups` to the groups allowed to use Hermes. Phone approval uses the
public OIDC client; dashboard metadata uses the separate machine client. If Home Assistant resolves
the same issuer, public client, endpoint paths and Host header, one QR/account is shared, but each
provider still checks its own group list.

```sh
waveshare-bridge status
waveshare-bridge provider list
waveshare-bridge enroll
```

On the board open **Settings > Hermes**, choose the bridge and approve only when the six-digit host
and board codes match. Then scan **Phone sign-in**, complete 2FA/consent and use an account in an
allowed Hermes group. `waveshare-bridge boards` lists enrollments; `boards --remove ID` revokes a
board and `boards --revoke-phone ID` clears its phone approvals.

## Verify

- `status` and `provider list` show Hermes, Sparkles/Ask and the expected sign-in gateway.
- An open session creates a Sparkles bubble (a light in Sea), large while it works and small while it is idle.
- Ask switches among configured profiles and shows listening, working and reply states.
- Wrong machine scope/audience/client, expired tokens, JWKS failure, sign-out and disallowed groups
  fail closed. Group changes require sign-out and approval again.

For advanced configuration, revocation and troubleshooting use [SETUP.md](SETUP.md), the
[stock SDK contract](GADGET-SDK.md), [dashboard plugin](dashboard-plugin/README.md),
[Kotaro art reference](KOTARO.md) and [security model](../../docs/SECURITY.md).
