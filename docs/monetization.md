# Monetization notes — maq-local-music

The app stays free and open source (MIT). No paid version, no feature
locks, no telemetry. The only monetization path under consideration is
voluntary donations.

## Donation options

| Option | How it works | Notes |
|---|---|---|
| **PayPal.Me** | Create `paypal.me/<user>`, link it in the README and `.github/FUNDING.yml` | Simplest; PayPal keeps ~5% + fixed fee per transaction |
| **GitHub Sponsors** | Enroll at github.com/sponsors, link PayPal/Stripe/bank | Sponsor button on the repo and profile; country eligibility applies |
| **Ko-fi / Buy Me a Coffee** | Tip platform, payout via PayPal/Stripe | Popular with devs; Ko-fi also supports memberships |
| **Liberapay** | Non-profit, recurring donations (Patreon-style) | Very FOSS-aligned; smaller reach |
| **Open Collective** | Transparent project finances, covers costs (domain, services) | More overhead, better once the project has expenses |
| **Crypto** | BTCPay Server or static address in README | Optional extra; small audience for desktop utilities |

## Where the links go

1. **`.github/FUNDING.yml`** (repo root) — GitHub renders a "Sponsor"
   button on the repository page automatically. Supported keys:
   `github`, `patreon`, `open_collective`, `ko_fi`, `tidelift`,
   `community_bridge`, `liberapay`, `issuehunt`, `lfx_crowdfunding`,
   `polar`, `buy_me_a_coffee`, `thanks_dev`, `custom`.
   For PayPal use the `custom` key with the `paypal.me` URL.
2. **README** — a short `## Support` / `## Donate` section near the end.
3. **Inside the app** (optional) — a discreet link in the help dialog;
   for an offline local player this may feel forced, most FOSS apps
   only link from the README.

## To set up the PayPal donation

1. User creates/claims `paypal.me/<username>` in their PayPal account
   (or a PayPal "Donations" button for a business account).
2. Give me the `paypal.me` link (or PayPal email, if using a donate
   button URL instead).
3. I add `.github/FUNDING.yml` + the README section and push.

## Realistic expectations

Donations for a small FOSS utility are typically symbolic (a few dollars
a month at most). The real value of staying libre is reputation and
portfolio; if revenue is ever wanted, the usual path is services around
the project (custom setup/support), not charging for the app.
