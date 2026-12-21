# Enshrouded Living Village

**Alpha · Windows Local worlds · Source and research snapshot**

Living Village is a Chorus Reef Productions experiment in making rescued Enshrouded residents feel like village inhabitants. **Only Staff Fans** uses the Summoning Staff to seat residents, assemble gatherings, recall saved arrangements, and release residents back to their routines. Related experiments cover seated music, sleep and wake recovery, ambient dialogue, and native resident-to-resident interactions.

Start with the [Living Village Guide](Living%20Village%20Guide.md). It records observed behavior, failed approaches, and the limits of each result. The guide spans several alpha versions.

## Source and evidence

| Area | What this snapshot shows |
| --- | --- |
| [Seating, gatherings, and music](runtime/) | The Only Staff Fans 0.2.19 controller, native adapter, UI, tests, and local music preparation. Earlier live trials demonstrated group seating, release, bedtime behavior, and Valory’s lute performance. Chair reservations, approach caches, occasional visual bobbing, and recall across reloads remain important test cases. |
| [Bed recovery](bed-recovery/) | A failed path from mattress to aisle and a successful aisle-to-aisle path established a practical recovery point. The code checks the bed owner, reservation, and nearby floor before displacement. Nighttime failure and morning fallback have live evidence. Interrupted wake-up recovery was checked in simulation. |
| Saved homes and social targets | Temporary activities can alter a resident’s saved home in some native flows. The guide documents what we saw and how controls preserve the original placement. It also distinguishes native social-target selection from visible gestures or lip movement. These are research findings and incomplete experiments. |
| [Dynamic NPC Dialogue](dialogue/) | Independent experimental source for sequential or shuffled ambient text. This snapshot includes public sample text and excludes private village writing. It may differ from Nexus artifacts and makes no claim about the availability of a Nexus download. |

## Build scope

- **Only Staff Fans 0.2.19** targets Enshrouded Windows game-data build **1317040**, Steam build **27093864**, and standalone **EMF 0.6.24** with native C API **49**. The [build guard](runtime/native/engine_build.h) identifies the exact executable. The runtime was observed registering under stock EMF on that build. In-world acceptance varies by feature and version, as recorded in the guide.
- **Dynamic NPC Dialogue 0.3.0** uses EMF C API **14 or later**, plus an EML-compatible content patcher. Its source guards name Windows data builds **1287369**, **1314962**, and **1317040**. Those are the only targets represented here.
- Enshrouded 1.0 shipped without official mod support. The work uses community tooling. Earlier research includes EMF and Kiln-hosted configurations, while the 0.2.19 seating source here targets standalone EMF. Compatibility with later game or framework builds, multiplayer, and dedicated servers is unverified. [Keen’s FAQ](https://enshrouded.com/en-US/faq) · [EMF 0.6.24](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.24)

This is an engineering reference. The repository contains original source, selected tests, and documentation. It carries no installable build, game assets, saves, or generated music. The optional music tools expect a local installation. The original software and documentation can be reused under the grants in [LICENSING.md](LICENSING.md). Upstream components retain their own terms.

We welcome technical questions, corrections, and findings from other modders and Keen developers in GitHub Issues.

## A note from the modder

I wanted to see the people I’d rescued sit down to dinner together. That meant thinking about what happens when dinner is over. Can everyone go home, find their own bed and get on with the next day?

I design and playtest Living Village for **Chorus Reef Productions**. I chose the Summoning Staff for directing gatherings because it’s already the tool players reach for when they want to move a resident. One of my playtesting questions is what happens after a resident gets stuck on a bed. Moving them to the floor is only half the job. They need to keep their bed assignment and be able to walk away on their own.

I’m a disabled modder. I use OpenAI’s Codex and ChatGPT as accessibility tools to help write code, investigate problems, run tests and document the results. I decide what belongs in the village, what needs another pass and what’s ready to share.
