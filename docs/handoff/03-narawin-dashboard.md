# Handoff: Narawin Chotivit

Role: **UI/UX & Dashboard Developer** (new role from 16 Nov; before this, Mewatee had it)
Read first: `README.md` in this folder, the root `README.md`, the course spec (MyCourseVille).

## Your goal
Make the NETPIE dashboard that shows the user's day, and the Telegram bot that sends alerts and answers commands.
They must be clear and easy to use with little instruction (User Experience level 3).

## What you own
- NETPIE dashboard. Export its JSON to `dashboard/netpie-dashboard.json` and commit it after each change.
  Put screenshots in `dashboard/screenshots/`.
- `laptop/telegram_bot.py` (runs on the laptop, next to the broker).
- Course items: M5 (dashboard part), M6 (notification), User Experience 3 points, slides design.
- Design target: https://claude.ai/artifact/9PzKNCyKPxKW611Y4iuuXw
  NETPIE cannot do everything in that design. Use it as the target, not as a must.

## What you get from others
| From | What |
|---|---|
| Phonlaphat | NETPIE device access, the shadow fields, the event topic `@msg/daydial/event`, broker login. |
| Pornpipat | Alert rules and thresholds, the activity list, the `daydial/gw/alert` format. |

## What you give to others
| To | What |
|---|---|
| Phonlaphat / Pornpipat | `daydial/gw/cmd` messages from the bot, for example `{"cmd":"private","on":true}`. |
| Napatpong | Dashboard and chat screenshots, alert time (event → Telegram) for the metrics. |

## Tasks
| Dates | Task | Done when |
|---|---|---|
| 16–18 Nov | Get NETPIE access. Dashboard v1: current activity, last event, bed1 / gw1 / cam1 online, desk light level and someone at the desk (from gw1). Create the bot with @BotFather; token in config (never in the repo). Send a test message from Python. | Dashboard shows live data from gw1. **Needed for the video.** |
| 19–24 Nov | Today totals for the 6 groups (bars or gauges). Event list or timeline. Alerts from `daydial/gw/alert`: gaming/video too long, sitting 60 min without a break, room too dark while reading. | Each alert fires in a test. |
| 21–27 Nov | Polish the UI: group colors match the dial. Commands `/today`, `/private`, `/gym`, `/class`, `/week`. Alert cool-down: max 1 alert of each type per 30 min. | A new person understands the dashboard without help. |
| 28 Nov–4 Dec | Get feedback from the 3 testers. Fix what confuses them. | Feedback notes given to the PM. |
| 5–8 Dec | Design the slides. Write the dashboard part of the report. | Slides ready by Sun 6 Dec. |

## Notes
- Group colors: sleep `#3F4FA8`, study/work `#178270`, entertainment `#E07B24`, eating `#E5BE3A`,
  outside `#6FA8D6`, other `#9AA3AD`.
- The plan says the dashboard computes the totals from events. If the NETPIE widgets cannot do this,
  ask Phonlaphat to put the daily totals in the shadow (`today_min`).
- Thresholds to agree with Pornpipat: "too long" for games/video (suggest 90 min);
  "too dark" uses the raw LDR value from gw1 (threshold from Phonlaphat's calibration).
- Bot: use long polling (`python-telegram-bot`). Only the user's own chat ID may send commands.
- The bot runs on the laptop. If the laptop is off, there are no alerts. Show this on the dashboard (laptop online / offline).
- Never send photos in Telegram. Only labels and times.

## Push to GitHub
Push from your own account. The Telegram bot token and your chat ID go in `laptop/.env`. Never push `.env`.

| When | Push |
|---|---|
| By Tue 17 Nov | First commit: `dashboard/` folder with a short README. |
| 16–18 Nov | `dashboard/netpie-dashboard.json` (export), `laptop/telegram_bot.py`, `laptop/.env.example`. |
| 19–24 Nov | New dashboard export + `dashboard/screenshots/`, alerts in `telegram_bot.py`. |
| 21–27 Nov | Bot commands `/today /private /gym /class /week`, latest dashboard export. |
| 28 Nov–4 Dec | `docs/feedback.md` (tester answers, no real names). |
| 5–8 Dec | Slides (PDF) + dashboard screenshots in `docs/`. |

## Proof to collect
- Dashboard screenshots (day view, all nodes visible), chat screenshots of each alert and command, tester feedback.

## Who to ask
Data fields: Phonlaphat. Rules and thresholds: Pornpipat. Dates and blockers: Napatpong.
