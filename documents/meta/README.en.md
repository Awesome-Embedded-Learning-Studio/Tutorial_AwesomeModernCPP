# Tutorial_AwesomeModernCPP

[中文](../../README.md) | English

> A modern C++ tutorial that is still under construction, built for engineering practice. We want C/C++ to be freed from the letter of the law, and to move step by step from basic language features into engineering practice. Coverage tries to include, but is not limited to, basic and modern C++ syntax, standard library usage and analysis, concurrency, performance analysis, C++ engineering, domain applications, and open-source project study.
>
> The first line of code belongs to Hello World. Every line after that belongs to a world of your own.
>
> Okay, no more daydreaming. Click the image below and start your journey!
<p align="center">
  <a href="https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/en/">
    <img src="../images/screenshots/01-home.png" alt="Docs site home preview · click to open" width="860">
  </a>
</p>

![C++](https://img.shields.io/badge/C%2B%2B-11%20%7C%2014%20%7C%2017%20%7C%2020%20%7C%2023-blue?logo=c%2B%2B)
![Release](https://img.shields.io/github/v/release/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP)
![Tag](https://img.shields.io/github/v/tag/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP?sort=semver&label=tag)
![License](https://img.shields.io/github/license/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP)
![Build](https://img.shields.io/github/actions/workflow/status/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/deploy.yml?branch=main)
![AI agent ready](https://img.shields.io/badge/AI%20agent-ready-7C3AED)

<p align="center">
  <a href="https://qm.qq.com/q/cD89HxtmUg">
    <img src="../public/qq-group.svg" alt="QQ Group QR code · group ID 1107100989 · scan to join" width="170">
  </a>
  <br>
  <a href="https://qm.qq.com/q/cD89HxtmUg">
    <img src="https://img.shields.io/badge/Join_the_QQ_Group-1107100989_Chinese_chat-12B7F5?logo=qq" alt="QQ Group (ID 1107100989) · click to join" />
  </a>
</p>

---

## What's in here?

So far we have 10 standard volumes. They try to go from C/C++ fundamentals all the way through modern syntax, concurrency, performance analysis, engineering practice, and what C++ looks like in a few real-world domains today.

We are trying to put C++ at your fingertips. So we are working to give every article code you can run directly, to wire up the concepts lying on the screen, and to throw them at CI machines for verification.

> All of that, just to show the kids really got it right and nobody fat-fingered the code.

<p align="center">
  <img src="https://img.shields.io/badge/articles-430%2B-blue" alt="articles">
  <img src="https://img.shields.io/badge/C%2B%2B-11%20%7C%2014%20%7C%2017%20%7C%2020%20%7C%2023-009688" alt="C++ standard">
  <img src="https://img.shields.io/badge/embedded-STM32%20F1-FFC107" alt="embedded">
  <img src="https://img.shields.io/badge/examples-CMake%20%7C%20CI%20verified-3F51B5" alt="examples">
</p>

## Who is it for?

> A quick heads-up: this repo is very young, much of the content is still under development, and some of it is LLM drafts waiting to be polished. If you like, drop a little ⭐ and watch it grow.

Bros planning to learn C/C++ systematically · bros with C or embedded experience · bros who know C++ and want to fill in the engineering side · folks who want to see how C++ is actually written in their field

## Highlights

<table>
  <tr>
    <td width="50%" align="center"><h4>🔧 From syntax to silicon</h4>We are writing modern C++ onto bare-metal STM32F103. Registers, interrupts, zero-overhead abstraction, cross-compilation and linker scripts, station by station. C++ is the lead, the chip is a prop.</td>
    <td width="50%" align="center"><h4>🎬 Watch concepts move</h4>How the pointer changes hands in move semantics, where find_if stops: both are animations you can play, pause and step through. There are also 800+ animated terminal cards, typing the command character by character and printing the output line by line.</td>
  </tr>
  <tr>
    <td align="center"><h4>💻 No board? Light it up anyway</h4>Renode is the verification environment: the firmware runs on a virtual Blue Pill, and the register and UART output are the evidence. Without a board you can still follow 26 commits and write ZerOS, a C++23 bare-metal RTOS, from an empty repo to v0.1.0.</td>
    <td align="center"><h4>📇 C++ feature reference cards</h4>42 cards cover the main features from C++98 to C++23. Each card has core API signatures, a minimal compilable example, embedded suitability and compiler support. Look up the syntax you forgot without digging back through a whole chapter.</td>
  </tr>
  <tr>
    <td align="center"><h4>🔍 Real source, real talks</h4>Vol.9 reads four Chromium components one by one, OnceCallback, WeakPtr, flat_map and NoDestructor, 55 articles in all. Vol.10 collects notes on 7 CppCon talks plus the 11 stops of C/C++ Through the CPU's Eyes.</td>
    <td align="center"><h4>🌐 Engineered + bilingual</h4>A VitePress site with search and dark mode, auto-deployed to GitHub Pages on every push. Chinese main line plus English translation, 800+ documents to read side by side.</td>
  </tr>
</table>

## Start here

Sit tight! The link below is the fastest way to go all in on C++.

- [Online documentation](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/en/)

Prefer it local? No worries, just clone:

```bash
git clone https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP.git
cd Tutorial_AwesomeModernCPP

pnpm install
pnpm dev
# Visit http://localhost:5173/Tutorial_AwesomeModernCPP/
# On WSL you may need pnpm dev --host!
```

Production build and preview:

> HINT: **Windows builds are not checked for now, which means you most likely cannot build this project on Windows. If you need support, open an issue to ping us, or fork it and fix it yourself.**

```bash
# If your CPU has more than 4 cores, we recommend speeding up the build.
# The default script is tuned for CI, and the GitHub runners are a bit small qaq
BUILD_CONCURRENCY=8 pnpm build
pnpm preview
# Visit http://localhost:4173/Tutorial_AwesomeModernCPP/
```

Want to run the code? Every example is its own CMake project, verified in CI. Pick any directory and build it:

```bash
cmake -S code/examples/chapter05/06_array_vs_stdarray -B build && cmake --build build -j${nproc}
```

## Content guide

Wondering where to start?

→ [Tell me where I should start](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/en/roadmap/)

## Local development and quality checks

<details>
<summary>Common commands</summary>

| Command / script                                            | Purpose                                                                          |
| ----------------------------------------------------------- | -------------------------------------------------------------------------------- |
| `pnpm dev`                                                  | Start the VitePress dev server with hot reload (PS: add `--host` if WSL can't see it) |
| `pnpm build`                                                | Production build, per-volume parallel, with merged search index                  |
| `pnpm build:single`                                         | Run the regular single VitePress build                                           |
| `pnpm check:links`                                          | Check internal Markdown and component links                                      |
| `pnpm preview`                                              | Preview the production build                                                     |
| `pnpm hooks:install` / `scripts/setup_precommit.sh`         | Install pre-commit checks                                                        |
| `pnpm coverage`                                             | Show English translation coverage                                                |
| `pnpm coverage:update`                                      | Update the English coverage badge in `README.md`                                 |
| `.venv/bin/python scripts/validate_frontmatter.py`          | Validate article frontmatter                                                     |
| `.venv/bin/python scripts/check_quality.py documents/`      | Run content quality checks                                                       |
| `.venv/bin/python scripts/build_examples.py --host`         | Build host-side CMake examples                                                   |
| `.venv/bin/python scripts/build_examples.py --stm32`        | Build STM32 example projects                                                     |

</details>

## If you're a reformist... let an AI coding agent help

This project is ready for AI coding agents out of the box, and you're welcome to use an agent for learning or contributing:

- 🤖 [AGENTS.md](../../AGENTS.md) — vendor-neutral entry point (Claude Code / Cursor / Copilot / Codex / … all read it)
- 📚 [Learn C++ with an agent](../../.github/learning-with-agents.md) + [common C++ misconceptions FAQ](../../.github/faq.md)
- ✍️ Writing style card [.agents/style/writing-style.md](../../.agents/style/writing-style.md), reusable skills under [`.agents/skills/`](../../.agents/skills/)

## Contributing

We! Warmly! Welcome! All friends! Fixing docs! Improving examples! Adding chapters! Proofreading translations! Reporting issues!

Even a casual content suggestion or a quick gripe is a huge help to our work.

> If you have an idea, submit it to [Community Articles](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/en/community/). Of course, please read [CONTRIBUTING.md](../../.github/CONTRIBUTING.md) first~

Questions? Open an issue on [GitHub Issues](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/issues).

## Contributors

Whether you reported a problem or helped build something, you deserve a deep bow from us. Thanks to everyone who has contributed to this project!

Thanks to these friends! 👉 [CONTRIBUTORS.md](CONTRIBUTORS.md).

> See [CONTRIBUTING.md](../../.github/CONTRIBUTING.md) for how to contribute~. It is not limited to code: UI design, illustrations, issue reports and content suggestions all count!

## Acknowledgements

We believe software engineering keeps moving forward on the shoulders of those before us. This project does too, and we were deeply inspired by these projects and sites.

Respect to the pioneers!

- [modern-cpp-tutorial](https://github.com/changkun/modern-cpp-tutorial)
- [CPlusPlusThings](https://github.com/Light-City/CPlusPlusThings)
- [CppCon](https://www.youtube.com/user/CppCon)
- [C++ Reference](https://en.cppreference.com/)

## License & Contact

- **License**: [MIT License](../../LICENSE). You know the drill: change it, fork it, deploy and redistribute it freely. Let knowledge travel further~
- **Issues**: [Open an issue](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/issues). Any question, or any significant problem in the code, just file it. We respond as soon as we see it.
- **Email**: Bomb this inbox with anything: <725610365@qq.com>. We reply as soon as we see it.
- **QQ Group**: TAMCPP chat group (ID `1107100989`), [click to join](https://qm.qq.com/q/cD89HxtmUg)
- **Organization**: This project belongs to [Awesome-Embedded-Learning-Studio](https://github.com/Awesome-Embedded-Learning-Studio)!
