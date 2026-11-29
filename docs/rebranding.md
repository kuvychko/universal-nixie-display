# Universal Nixie Display — Rebranding and companion website plan

**Date:** 2026-11-28  
**Status:** Phase A done on 2026-11-28, with two changes from this plan. The section and the
subtitle use **"Mathematics in motion"** in place of "a mathematical playground" (the author's
choice). Each demonstration is illustrated by its touchscreen, rendered from the firmware's own
code ([tools/tft_render](../tools/tft_render/README.md)), until Phase B's photographs and films.
Phase B (filming) and later are open.

## 1. Purpose and positioning

The original project set out to build a programmable numeric display using Nixie tubes and a dekatron. The finished instrument has acquired a more interesting identity: an everyday clock and a physical playground for mathematical exploration.

The rebranding should make these two uses central, while preserving the substantial educational and engineering material already developed. This is a change of emphasis, not a new project, a new hardware design, or a wholesale website redesign.

**Proposed positioning:** A Nixie clock and interactive mathematical playground, bringing numbers, patterns and motion to life with vintage display tubes and modern computation.

**Project name:** Keep Universal Nixie Display, the repository name, and all existing URLs. Use a descriptive subtitle to communicate the new identity. There is no need to invent a product brand.

Possible subtitles:
- **A clock and a mathematical playground.** (Recommended: direct, memorable, and expandable.)
- Mathematics in motion, with Nixies and a dekatron.
- Vintage display tubes. Modern computation. Mathematics to explore.

The clock is the everyday use; mathematics is what makes this clock distinctive. The technology and engineering story explain how it is possible. General-purpose USB control remains an important capability, but no longer needs to lead the story.

## 2. Assessment of the current website

Review baseline: published website and public repository as accessible on November 28, 2026. The assembled display and ten mathematical demonstrations are documented in the current site and firmware v0.3. This review concerns published content and information architecture; it is not an interactive browser, media playback, accessibility or hardware acceptance test.

| Existing page | Assessment | Proposed change |
|---|---|---|
| Home (`website/index.md`) | Finished clock photograph and a compelling contrast between the two tube technologies; mathematics is not yet a central entry point. | Lead with clock and mathematics; move tube physics into a distinct exploration section; retain the photograph and a concise safety notice. |
| The display (`website/display.md`) | Good overview of hardware, controls, built-in modes and remote control. The ten demos are compressed into one long inventory. | Keep the URL and overview. Develop the clock and controls; replace the dense demo inventory with a short introduction and gallery link, retaining useful anchors. |
| How a dekatron counts | A substantial educational resource with interactive models, circuit explanation, observations, history and references. | Preserve its structure and independent value. Update stale operating-speed statements after checking logs. |
| How a Nixie shows a digit | Concise and effective explanation; planned interactive stack remains outstanding. | Preserve; eventually implement the numeral-stack interaction, but do not block the rebranding on it. |
| Build and investigate (`website/build.md`) | Strong photographic record of the build and direct links to engineering documents. | Retain the narrative. Add a compact current hardware-status summary and direct links to both controller boards. Keep the future build guide separate from the rebranding. |
| Safety | Essential for the hardware and bench experiments. | Retain the existing page, relevant warnings, and links; keep hazardous-voltage work clearly distinct from normal use of the enclosed instrument. |
| About | Useful sources, authorship, licensing and sponsorship information. | Expand the motivation to include mathematics; update sponsor and board status. |

The current Material for MkDocs implementation, static hosting, navigation conventions, original photography, interactive diagrams and separation between explanatory website and engineering repository are all sound. Keep them.

## 3. Guiding principles

- **Lead with the experience, then reveal the mechanism.** Show what the display does before explaining how the tubes and electronics work.
- **Make mathematics inviting.** Begin with a question or surprising phenomenon, rather than a definition or algorithm.
- **Be intellectually generous.** Give visitors enough explanation to learn something even if they never build the instrument. Provide sources and code for further exploration.
- **Use the physical instrument as the centerpiece.** The combination of visible digits, a moving discharge and a conventional graphical screen is the distinctive element. Avoid presenting the demos as generic TFT animations.
- **Respect three levels of engagement.** A 30-second skim should communicate the idea; 2–3 minutes should reveal the mathematics and interaction; 10–15 minutes should lead to deeper explanation, references and implementation.
- **Keep the site durable.** New demonstrations should require adding a page and gallery entry, not reorganizing navigation or rewriting the homepage.
- **Show what is demonstrated, not merely planned.** Distinguish operational features, prototype investigations and future work. An assembled, functioning display is not necessarily a fully qualified reproducible hardware release.
- **Keep scope proportional.** This is a documentation and presentation pass, not an obligation to build a browser emulator or produce a collection of narrated films.

## 4. Proposed information architecture

Retain existing pages and URLs. Add a first-class mathematics section with an index/gallery and individual pages. Rename the display navigation label to emphasize the clock without moving `display.md`.

```text
Home
The clock & display
Mathematics
    Mathematical playground (gallery/index)
    Collatz hailstones
    Primes and the Ulam spiral
    Kaprekar's routine
    Monte Carlo π
    The logistic map
    Digits of π and e
    Pendulum
    Double pendulum
    Number bases
How the tubes work
    How a dekatron counts
    How a Nixie shows a digit
Build and investigate
Safety
About
```

There are ten firmware demo modes but nine proposed articles initially: π and e can share one article while keeping separate gallery entries, clips and mode-specific controls. Split the article later if the material warrants it.

A flat gallery is sufficient initially; use small thematic labels rather than deeper navigation groups. If the collection grows substantially, natural categories include numbers and sequences, probability and computation, dynamics and chaos, and mathematical patterns. Modes can span multiple categories.

Suggested `mkdocs.yml` navigation (preserves existing source paths; add only pages that actually exist):

```yaml
nav:
  - Home: index.md
  - The clock & display: display.md
  - Mathematics:
      - Mathematical playground: mathematics/index.md
      - Collatz hailstones: mathematics/collatz.md
      - Primes and the Ulam spiral: mathematics/primes.md
      - Kaprekar's routine: mathematics/kaprekar.md
      - Monte Carlo π: mathematics/monte-carlo-pi.md
      - The logistic map: mathematics/logistic-map.md
      - Digits of π and e: mathematics/digits.md
      - Pendulum: mathematics/pendulum.md
      - Double pendulum: mathematics/double-pendulum.md
      - Number bases: mathematics/number-bases.md
  - How the tubes work:
      - How a dekatron counts: how-it-works/dekatron.md
      - How a Nixie shows a digit: how-it-works/nixie.md
  - Build and investigate: build.md
  - Safety: safety.md
  - About: about.md
```

Keep existing deep links working, including `display/#built-in` and other established anchors. If headings change, add equivalent explicit anchors where needed. The gallery should not require a visitor to traverse the documentation tree to see all the demos.

## 5. Homepage: the new front door

### Suggested opening copy

> # Universal Nixie Display
> **A clock and a mathematical playground.**
>
> Six IN-14 Nixie tubes, an A101 dekatron and a small touchscreen form an unusual desktop instrument. Most of the time it can be a clock. Turn the knob and it becomes a way to explore mathematics — from prime numbers and curious arithmetic sequences to probability, oscillations and chaos.
>
> The Nixies give numbers a physical presence, the dekatron expresses motion and state through a moving glow, and the screen reveals the mathematical structure behind them. Three very different display technologies work together in one open-source instrument.

### Suggested page order

1. Project title and subtitle.
2. The existing finished-instrument photograph in clock mode (replace with a more polished hero photograph only when available). Keep a descriptive caption.
3. Two principal links: **Explore the mathematical playground** and **Discover the clock and display**.
4. A featured mathematics strip: three or four strong examples with real photographs or short clips, questions and links. Good initial choices are the logistic map, double pendulum, pendulum and number bases; Collatz is a particularly accessible alternative.
5. A short explanation of the three complementary display technologies. Retain the existing stateless Nixie/stateful dekatron contrast and link the original explainer for depth.
6. Two secondary pathways: **Understand the tubes** and **Build and investigate**.
7. Compact project status, repository link, safety notice and acknowledgement of PCBWay.

The main page should be a curated introduction, not a catalog of every mode or a detailed assembly report. Existing long-form engineering material stays accessible through direct links.

The physical device deserves one attractive photograph in a normal desktop setting, with the enclosure visible and all three displays legible. The current bench photographs belong primarily in the build story, where they are valuable evidence.

## 6. The clock and display page

Keep `website/display.md` as the canonical overview of the complete instrument. The clock should be treated as a real everyday application, not merely one of eleven presets.

Suggested structure:
- Finished instrument in clock mode, with the time, date and moving seconds indication visible.
- What the clock does: DS3231 temperature-compensated RTC, time/date display, seconds on the dekatron, time-zone and daylight-saving settings, sleep and night-dark behavior.
- Short clock clip (roughly 10–12 seconds is enough to show one complete dekatron revolution).
- Controls: rotary encoder, press/long press, touchscreen, selecting modes, setting per-mode speeds. Document behavior accurately against the firmware.
- From clock to mathematics: a brief transition and direct gallery link. Maintain a concise list or link index for existing readers.
- Three complementary display technologies: numerical value, motion/state, graphical context.
- Driven by a computer: retain USB/SCPI remote operation, and separate implemented commands from illustrative future applications. Link to the canonical host-interface document.
- Architecture and technical status links.

Do not describe the clock as radio-controlled or WWVB-synchronized until a successful reception is demonstrated. The receiver and scheduled synchronization attempts can be described as implemented but not yet verified. Likewise, do not advertise a separate built-in timer as a currently demonstrated mode unless it is actually present in the firmware.

## 7. Mathematical playground: the principal new section

### Gallery design

Use **Mathematical Playground** as the navigation/page title; **Mathematics in Motion** can be an editorial heading or a name for a video series.

Each gallery entry consists of:
- A photograph of the actual display in that mode, used as a video poster when a clip is available.
- A short, muted video clip where motion contributes to understanding.
- The demo title and one motivating question or striking observation.
- A link to the full explanation.

Use a responsive two- or three-column gallery on larger screens, a single column on narrow screens, consistent image ratios and concise captions. Avoid making every thumbnail simultaneously animate. Material's existing styles and a small amount of local CSS should suffice. No separate front-end framework is necessary.

### Demonstrations and capture plan

| Mode | Motivating question | What to show on the physical display |
|---|---|---|
| Collatz hailstones | How can two elementary arithmetic rules lead to such unpredictable excursions? | Start at 27; capture the climb to 9232 and eventual arrival at 1, with the logarithmic glow gauge and plotted trajectory. The full sequence has 111 steps; use speed control or an excerpt with a caption. |
| Primes | What happens when we arrange the integers in a spiral and mark the primes? | Ulam spiral developing; Nixies holding the last prime, the glow gauge measuring the gap, and a spin on a twin prime. |
| Kaprekar's routine | Why does rearranging and subtracting four digits lead to 6174, and what changes in other bases? | Digit-tile animation and convergence in base 10; a second clip or still for a nondecimal cycle and the all-starts view. |
| Monte Carlo π | How can random points tell us something precise about a circle? | Points accumulating, estimate changing, the dekatron eye narrowing as the absolute error decreases. Show fluctuations rather than imply monotonic convergence. |
| Logistic map | How does one simple quadratic iteration move from stability to chaos? | Adjust r through stable, period-doubled and chaotic regimes; show both cobweb and bifurcation views. Include a visible knob interaction. |
| Digits of π | Can a small microcontroller compute thousands of digits of π as we watch? | Live digit calculation, scrolling Nixies, digit-position glow and histogram. |
| Digits of e | Does a completely different mathematical constant exhibit similar digit statistics? | The e spigot and its own digit histogram, with the same three-display presentation. |
| Pendulum | Why does an ordinary pendulum slow down as its swing gets larger? | Physical glow moving in synchrony with the simulated pendulum, period readout and phase-space view. |
| Double pendulum | How can two nearly identical initial conditions lead to dramatically different motion? | The two trajectories beginning together and separating; use a large starting angle and a clip long enough to make divergence visible. |
| Number bases | What patterns change when we change the base of arithmetic? | Switch bases in the repeating-decimal star view and Pascal-triangle residue view; show both as distinct sub-experiences. |

### Template for an individual demonstration page

```markdown
# [Demo name]

[One intriguing question or surprising observation.]

[Actual instrument photograph or short video with poster and caption.]

## Try it on the display

[How to select the mode; two or three things to try with the knob/touchscreen.]

## What you are seeing

- **Nixies:** [Displayed number and its meaning.]
- **Dekatron:** [What the glow position, speed or width represents.]
- **Touchscreen:** [Plot, explanation, or context.]

## The mathematics

[Motivation, rule or equation, a worked example and interpretation.]

## Things to explore

[Two or three variations or questions, including interesting edge cases.]

## Under the hood

[Optional technical details, numerical methods, limits and verified results.]

[Links to the relevant source code and mathematical references.]
```

Do not force every page to become a long article. The first version may be just the question, photograph, instructions and a few explanatory paragraphs. Expand selectively as new investigations produce interesting material.

### Mathematical accuracy and opportunities for deeper exploration

- **Collatz:** Distinguish the observed finite trajectories from the unproved general conjecture. Document the six-digit display limit and overflow behavior.
- **Primes:** The Ulam spiral is a visual representation, not proof of a law governing prime distribution. Twin primes provide a natural further question.
- **Kaprekar:** State the four-digit decimal result with leading zeros allowed and repdigits excluded. This is a finite system, so other bases may be studied through directed functional graphs, attractors, cycles and basin sizes. The firmware's three-/four-digit option adds useful depth.
- **Monte Carlo π:** Explain the sampling estimator and its statistical uncertainty; the typical error scale decreases as the inverse square root of sample count, not monotonically on any individual run. The glow eye represents actual error against a reference in this implementation, rather than a confidence interval.
- **Logistic map:** Show the difference between an orbit, a cobweb plot and a bifurcation diagram. Treat numerical period/chaos labels as diagnostics rather than mathematical proofs, and mention periodic windows.
- **π and e:** The firmware computes 10,000 digits live. Its PC checks against reference values are worth highlighting separately from shorter on-device checks. Finite digit histograms and chi-square statistics do not establish normality or randomness; normality of π and e in base 10 remains unproved.
- **Pendulums:** Connect the measured/simulated period, amplitude dependence, phase portraits and energy. For the double pendulum, distinguish sensitivity to initial conditions from numerical error and document integration and energy-drift checks.
- **Number bases:** Clarify that the star patterns reflect repeating base-b representations, while Pascal's triangle is coloured by residues modulo b. These are related but distinct uses of b. Modulo colouring does not mean the triangle's binomial coefficients change with their written numeral representation. Prime moduli and prime powers offer a route to deeper number theory.

These explorations are content opportunities, not requirements for a first gallery release. The existing firmware documentation is already a valuable source for accurate implementation details.

## 8. Media strategy: record once, reuse everywhere

The goal is to make motion visible without turning this into ten separate video-production projects. Record the actual working instrument, with no narration or elaborate editing required.

### Deliverables

- One strong finished-device hero photograph.
- One representative poster for each of the ten demos, plus the clock.
- One 10–30 second silent clip per mode where appropriate. Use longer clips for sequences such as double-pendulum divergence, or label excerpts clearly.
- One optional 60–120 second showcase montage for the homepage, LinkedIn and YouTube.
- Optional extra stills for modes with alternate views (Kaprekar, logistic map, number bases, digits).

The gallery can be published with still photographs first. Clips can be added incrementally. Prioritize modes whose motion matters most: pendulum, double pendulum, logistic map and Kaprekar; number bases deserves a short interaction clip showing the switch of base/view.

### Recording workflow

1. Mount a camera or phone on a tripod, approximately frontal and high enough to see the Nixies and TFT clearly. Use a neutral background and soft ambient light. Keep the enclosure visible.
2. Lock exposure, focus and white balance where possible. Test 30 and 60 fps and shutter settings for TFT refresh bands, digit-switch artifacts and glow effects; do not assume either frame rate is automatically best.
3. Record a few seconds of the clock and each demo in one session, with the setup unchanged. For selected modes, show a hand turning the encoder or touching the screen. Hold each interesting view long enough to read it.
4. Use SCPI mode/speed selection where useful, and manual interaction where it communicates the mathematics. Note timestamps or use a simple script to log the start/end of each segment. Verify the actual host command names against `docs/host_interface.md`.
5. Extract segments and posters with FFmpeg; keep the original high-resolution recording outside the public repository. If clips are not seamless, use replay rather than an artificial loop that implies continuity.
6. Assemble the optional showcase from the same segments. A few short captions are enough: time, numbers, patterns, chaos, mathematics in motion. Avoid music unless it serves a purpose and is licensed.

Example extraction commands (illustrative time ranges and names; adjust after reviewing the footage):

```bash
ffmpeg -ss 00:02:14 -i session.mp4 -t 20 -an \
  -vf "scale=960:-2" -c:v libx264 -crf 24 -pix_fmt yuv420p \
  -movflags +faststart collatz.mp4

ffmpeg -ss 00:02:20 -i session.mp4 -frames:v 1 \
  -vf "scale=960:-2" -q:v 3 collatz.jpg
```

A CSV manifest (`mode,start,duration,poster_time`) and small extraction script are optional if repeated capture sessions become common. Do not build this tooling if simple manual extraction is sufficient.

### Website media implementation

- Use local MP4/H.264 clips with `playsinline`, muted playback, a poster, and visible playback controls or an accessible play/pause mechanism. WebM is an optional alternative, not a requirement.
- Do not autoplay the entire gallery. Prefer user-initiated playback with `preload="none"`; optionally allow one selected clip to loop. Respect reduced-motion preferences and ensure static fallbacks remain meaningful.
- Keep clips compact, ideally a few MB each, rather than committing large masters or animated GIFs. Check legibility on phones before aggressive compression. Set a practical total media budget after testing, not an arbitrary hard target that makes text unreadable.
- Use static images and descriptive captions for visitors with JavaScript disabled or limited bandwidth. No mathematical explanation should depend solely on motion or orange glow.
- Use relative, subpath-safe asset URLs. Test the rendered MkDocs pages at the actual GitHub Pages project subpath; raw HTML relative URLs may resolve differently from Markdown links.
- Extend the existing `tools/check_site.py` to validate local video and poster references if it does not already do so.
- Strip private metadata from published assets as appropriate. Preserve the established licensing and attribution conventions; keep original masters and unneeded outtakes outside the repository.

Suggested layout (new paths, not a claim that these files exist):

```text
website/
  mathematics/
    index.md
    collatz.md
    primes.md
    kaprekar.md
    monte-carlo-pi.md
    logistic-map.md
    digits.md
    pendulum.md
    double-pendulum.md
    number-bases.md
  assets/
    demos/
      clock.jpg
      clock.mp4
      collatz.jpg
      collatz.mp4
      ...
```

Start with ordinary Markdown cards/links or the existing Material-compatible HTML and CSS conventions. Only introduce a data-driven gallery generator if maintaining repeated content actually becomes a problem.

## 9. Repository and metadata rebranding

The GitHub landing page should reflect the completed instrument and link visitors to the more engaging companion site. It does not need to duplicate the mathematical articles.

Suggested README introduction:

> Universal Nixie Display is an open-source desktop clock and interactive mathematical playground, built with six IN-14 Nixies, an A101 dekatron, an ESP32 touchscreen and a rotary encoder. Ten built-in mathematical demonstrations combine glowing digits, a moving discharge and graphical explanations, from prime numbers to deterministic chaos. The display can also be driven by a computer over USB.

Suggested README order:
1. Introduction and finished-device hero photo.
2. Links to the clock, mathematics gallery, tube explainers and engineering documentation.
3. A concise demonstration summary and a link to the showcase clip when available.
4. Current project status, safety warning and architecture.
5. Hardware, firmware, reproduction documentation and build status.
6. Acknowledgements and licences.

Keep earlier bench and board milestones; consolidate or move lengthy milestone material to the existing build/bring-up documentation if it interferes with the README's introductory role. Do not lose experimental history.

Suggested GitHub About description: **Open-source Nixie clock and mathematical playground with six IN-14 tubes, an A101 dekatron and interactive demos of numbers, patterns and chaos.**

Suggested topics to add where appropriate: `mathematics`, `math-visualization`, `nixie-clock`, `chaos-theory`, `educational`, `embedded-systems`. Preserve important hardware discovery topics.

Update `site_description` in `mkdocs.yml` and the existing Open Graph/metadata configuration to emphasize the clock and mathematical playground; preserve the current theme, light/dark support and static architecture. Check social preview images for the homepage and math gallery. Make the gallery a direct destination from the author's personal website or project announcements rather than sending every visitor through the engineering README.

## 10. Small factual and editorial cleanup

The newly assembled instrument makes a few earlier construction-stage statements obsolete. Reconcile these as part of the rebranding; do not silently rewrite historical observations.

- [ ] Homepage: retire the generic clock/timer/toy lead; describe the demonstrated clock and mathematical modes.
- [ ] Display page: clarify that Kaprekar's decimal convergence excludes repdigits, and explain leading-zero treatment. Preserve the implemented three-/four-digit options in the detail page.
- [ ] Dekatron page: its published speed section still describes a 200 steps/s plan. Update with the verified November characterization, distinguishing the A101's 1,000 steps/s rating, 4,000 steps/s demonstrated clean counting, exploratory 5,000 steps/s result with modified pulse sequencing, and chosen 2,000 steps/s operating rate; confirm these against the canonical test logs before publishing. Keep earlier 200 steps/s measurements as dated milestones.
- [ ] Nixie page: change the Phase 2 promise into an accurate description of the still-pending interactive numeral-stack explainer. Check the real stack order before presenting a mechanically accurate diagram.
- [ ] Build page: update the old validation wording to describe what passed and what remains; include the Nixie board's schematic, BOM and assembly links alongside the dekatron board.
- [ ] README: the Nixie hardware summary still describes the board as not built, and some repository layout entries still mark implemented firmware as planned. Update those entries and the sponsorship status.
- [ ] About: update the Nixie board sponsorship statement from the earlier in-fabrication state; preserve acknowledgements and source references.
- [ ] Status: use a consistent dated summary throughout. As assembled on November 28, the display is operational with clock and demos; WWVB reception, remaining enclosure tests and Rev A release/build guide work remain outstanding. Do not imply formal hardware qualification or successful radio sync.
- [ ] Check existing links, anchors, captions, alt text and site metadata.

## 11. Implementation phases

### Phase A — Reposition the website (no new video required)

- [ ] Agree on the subtitle and gallery name.
- [ ] Rewrite the homepage opening and reorganize its links.
- [ ] Update `display.md` to emphasize the clock, controls and programmability.
- [ ] Add a mathematics gallery with the ten demo entries and concise descriptions derived from verified firmware behavior.
- [ ] Create short individual articles or use gallery anchors until real articles exist; do not publish empty placeholder pages.
- [ ] Update MkDocs navigation, README, About, metadata and the original `docs/companion_site.md` plan (link to this document rather than duplicate it).
- [ ] Complete the factual cleanup relevant to the changed pages.

### Phase B — Photograph and film the working instrument

- [ ] Capture a hero photograph and a consistent set of demo posters.
- [ ] Record the clock and all demos in one session; capture alternate views and interactions for selected modes.
- [ ] Publish the most useful clips first and test playback/performance.
- [ ] Add the optional highlight montage and update social preview assets.

### Phase C — Grow the mathematical library organically

- [ ] Add richer explanations, worked examples and references as warranted by each demo.
- [ ] Expand mathematical observations from actual use of the instrument.
- [ ] Add new gallery entries alongside new firmware modes without changing the site structure.
- [ ] Complete the pending Nixie explainer and update the dekatron characterization narrative independently of the gallery launch.
- [ ] Add browser-based math interactions only when there is a specific teaching benefit beyond footage and prose. A full web replica of the hardware is outside scope.

### Phase D — Engineering completion (parallel, not a rebranding prerequisite)

- [ ] Complete the outstanding hardware checks and verify WWVB reception.
- [ ] Publish a reproduction guide only when the design and safety-critical checks are sufficiently mature.
- [ ] Reconcile the hardware release status and canonical project documentation.

## 12. Acceptance criteria

The initial rebranding is successful when:
- A new visitor can tell in 30 seconds that the object is a clock and an interactive mathematical instrument, and can reach either experience directly from the homepage.
- All ten mathematical modes are discoverable from one gallery, with a short meaningful explanation and an honest indication of what has been demonstrated.
- At least one finished-device photograph anchors the homepage; no fabricated hardware images are needed.
- The existing tube explainers, build history, safety information and source documentation remain discoverable at their original URLs.
- The clock's demonstrated capabilities and outstanding hardware work are accurately distinguished.
- Video playback is optional, accessible and bandwidth-conscious; the site remains useful without video or JavaScript.
- The new structure can accommodate another ten math demos without a redesign.
- Existing licences, credits, sponsor acknowledgement, and high-voltage warnings remain intact.

Run the existing verification workflow before deployment:

```bash
uv run --group docs mkdocs build --strict
uv run python tools/check_site.py
uv run --group docs mkdocs serve
```

Manually check the homepage, gallery, one math article, both existing tube explainers, build and safety pages in light/dark mode and on a narrow screen. Test deep links and local media on the deployed project subpath, keyboard controls, reduced motion and social preview metadata. Confirm the display-mode descriptions against firmware and actual behavior. These are proposed implementation checks; they have not been run as part of this planning review.

## 13. Review sources and scope

- [Published homepage](https://kuvychko.github.io/universal-nixie-display/)
- [The display](https://kuvychko.github.io/universal-nixie-display/display/)
- [How a dekatron counts](https://kuvychko.github.io/universal-nixie-display/how-it-works/dekatron/)
- [How a Nixie shows a digit](https://kuvychko.github.io/universal-nixie-display/how-it-works/nixie/)
- [Build and investigate](https://kuvychko.github.io/universal-nixie-display/build/)
- [About](https://kuvychko.github.io/universal-nixie-display/about/)
- [Repository README and status](https://github.com/kuvychko/universal-nixie-display)
- [Existing companion site plan](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/companion_site.md)
- [MkDocs configuration](https://github.com/kuvychko/universal-nixie-display/blob/main/mkdocs.yml)
- [Display firmware documentation](https://github.com/kuvychko/universal-nixie-display/tree/main/firmware/display)
- [Host interface](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/host_interface.md)

The proposed subtitle, page grouping, article split and media priorities are recommendations, not existing project decisions. No repository files or published pages were changed. Exact capture settings and the resulting media sizes should be determined experimentally. Some pages may have been served from cached crawl versions; reconcile any apparent stale statements against the latest repository before editing.

## 14. Long-term direction

The hardware construction has a natural endpoint. The mathematical exploration does not. The device can be a clock on an ordinary day and a place to try out an interesting mathematical idea on another. The website should become the growing record of those ideas, with the existing electronics and tube-physics material providing a durable foundation.

The aim is not simply to show what was built, but to share what can be discovered with it.
