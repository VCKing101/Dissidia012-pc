# Player survey

> 20 December 2026. While a survey is open, a notice over the title screen points players to it, and the System page
> opens it in the browser. Every copy that checks for updates sees it, not only players on Discord. Code:
> `port/host/d012_survey.cpp` (the fetch, the notice, the System page's rows) and `port/host/d012_survey_rules.cpp`
> (the file's format, the allowed sites and when the notice shows, tested by `d012_tests`).

## 1. Opening and closing a survey

The game reads [`online/survey.json`](../../online/survey.json) from main on GitHub, the same way it reads the
server's address from `online/server.json`. No release is needed to open or close a survey: edit the file on main.

```json
{
  "url": "https://docs.google.com/forms/d/e/.../viewform?usp=pp_url&entry.111={version}&entry.222={platform}",
  "until": "2027-01-31"
}
```

- **url**: the survey's address. Leave it empty (`""`) when no survey is open.
- **until**: the last day the survey is open, on the player's clock (`YYYY-MM-DD`). Leave it empty for no end date.
  After that day the notice and the Survey section go away by themselves.
- A new address counts as a new survey: players who opened or hid the last one see the notice again.
- GitHub caches the file for a few minutes, so a change can take that long to reach players.

The game opens only addresses on these sites (`survey_rules::kSurveySites`); any other `url` is ignored and the log
says so:

- `https://docs.google.com/forms/` and `https://forms.gle/` (Google Forms)
- `https://www.surveymonkey.com/r/` and `https://surveymonkey.com/r/` (SurveyMonkey)

Adding a site needs a release.

## 2. Filling in the version and platform

`{version}` and `{platform}` in the address become the game's version (`0.10.3`) and the player's platform
(`Windows`, `Linux`, `Steam Deck`, `Android`). The form then shows those answers already filled in, and the player
can change them.

With Google Forms:

1. Add two short-answer questions, such as "Game version" and "Platform".
2. In the form's menu (⋮), choose **Get pre-filled link**. Type `VERSION` and `PLATFORM` as the two answers, then
   **Get link** and copy it.
3. In the link, replace `VERSION` with `{version}` and `PLATFORM` with `{platform}`. Put the result in `url`.

A `forms.gle` short link cannot carry pre-filled answers: use the long `docs.google.com/forms/...` link for this.

To compare players on Discord with the rest, add questions such as "Are you on the Discord?" and "How did you
install the game?" (setup, RecompLauncher, zip, AppImage, Android app).

Leave Google Forms' **Limit to 1 response** off: it makes players sign in to Google.

## 3. What players see

- **The notice.** "A player survey is open", over the logos and the title screen, in the same band as the update
  notice, until the player presses a button. It shows on at most 3 starts of the game for each survey
  (`kNoticeStarts`). It does not show once the player has opened the survey or turned the notice off, or when the
  update notice has a newer version to show.
- **The System page's Survey section**, after Updates, while a survey is open:
  - **Open the survey** opens the address in the browser, with the version and platform filled in. The notice
    stops for that survey.
  - **Survey notice** turns the notice off, or back on for 3 more starts.
  - **Open until**, when `until` is set.
- The game looks for a survey only when it checks for updates at start (System, **Check when the game starts**).
  A copy built from source does not look, as it does not check. The request is
  the only thing sent, the same as the update check's. Answers go to the survey site, never to the game or the
  online server.

settings.ini keeps two values, each naming the survey by a hash of its address:

| Key | Value |
| --- | --- |
| `survey.closed` | the survey the player opened or turned the notice off for |
| `survey.notices` | `hash:count`, the starts the notice has shown on |

## 4. Tests

- `d012_tests` checks the file's format, the allowed sites, the filling in of fields (encoded, so a value cannot
  add a field of its own), the end date and when the notice shows.
- `D012_SURVEY_URL=<file or https address>` reads the survey from there instead of GitHub, and looks at start even
  in a scripted run (`D012_INPUT_SCRIPT`) or a copy built from source.
- The log names each step: `[survey] looking (at start)`, `[survey] a survey is open (<hash>)`,
  `[survey] notice shown (start N of 3)`, `[survey] opened`.
