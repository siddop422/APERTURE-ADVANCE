# ODD HAND — Poker Roguelike for Game Boy Advance

**Odd Hand** is a native GBA poker roguelike built for real GBA hardware and mGBA. It replaces the previous 3D portal prototype with a complete, original card-game campaign inspired by poker deck-builders.

## Play loop

Build poker hands from a shuffled 52-card deck. Select up to five cards, play them to score Chips × Mult, and beat the Small Blind, Big Blind, and a changing Boss Blind. Each blind gives you a cash reward and access to the shop. Buy Jokers to change your scoring engine, then push through eight Antes to win the run.

Included gameplay systems:

- Standard 52-card deck, shuffle, draw, discard pile, and hand refill
- Poker hand recognition: High Card, Pair, Two Pair, Three of a Kind, Straight, Flush, Full House, Four of a Kind, Straight Flush, and Royal Flush
- Chips and Mult scoring, hand-level upgrades, score target meter, cash rewards, and a run-best score
- Twenty-four escalating blinds across eight Antes, with Boss Blind penalties
- Three-offer Joker shop, 12 unique Joker effects, five Joker slots, and paid rerolls
- Run completion and game-over states
- Pause menu and settings for animations, sound, high contrast, and automatic hand sorting

## Original pixel-art sprites

The game contains its own compact sprite atlas in src/main.c: twelve 12×12 hand-drawn Joker emblems, three face-card portraits, four suit symbols, card fronts, and animated highlight/sparkle effects. They are native palette sprites drawn directly by the GBA renderer; there are no external images, fonts, online assets, or runtime dependencies.

## Controls

| GBA input | Action |
| --- | --- |
| D-pad Left / Right | Move card/shop selection |
| A | Select / deselect a card; buy a Joker |
| B | Play the selected poker hand; continue from shop |
| L | Discard selected cards; reroll in the shop |
| R | Sort hand by rank |
| SELECT | Clear card selection |
| START | Pause / resume; continue from shop |
| D-pad Up / Down | Navigate title, pause, and settings menus |

Select up to five cards with A, then press B to play. Press L to discard the selected cards without spending a hand. If no cards are selected, B plays the focused card as a High Card. In the shop, use Left/Right to choose an offer, A to buy, L to reroll for $2, and B/START to enter the next blind.

## Build

Requires arm-none-eabi-gcc, arm-none-eabi-binutils, and Python 3.

    make clean all

Output: build/odd-hand.gba.

GitHub Actions builds the ROM, checks its GBA cartridge header, launches it in mGBA in a headless smoke test, and publishes the odd-hand.gba asset to the v0.2.0 release for every successful push to main.

## Project structure

- src/main.c — card/deck engine, poker evaluator, scoring, Joker effects, blinds, shop, menus, sprite atlas, animation, and GBA renderer
- src/start.S — cartridge header and ARM7TDMI startup
- gba.ld — ROM/EWRAM memory layout
- Makefile — native GBA ROM build
- tools/fix_header.py — GBA header checksum
- .github/workflows/build.yml — build, mGBA smoke test, and release upload

Odd Hand uses original naming, pixel art, UI, and code; it is a fan-made poker roguelike inspired by the broad gameplay ideas of modern poker deck-builders, not a reproduction of Balatro's proprietary art, branding, audio, or code.
