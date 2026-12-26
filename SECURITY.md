# Security policy

## Supported versions

| Version | Supported |
| --- | --- |
| 35.x | Yes |
| 34.x and earlier | No |

The application is the Qt build in `native/`, and every language it runs is a C++ executor
in that build. The Python reference engine the ports were judged against was deleted at
18.0; its answers are frozen in `native/tests/golden/lang_corpus.json.gz`, which is data
read by a command and executed by nothing.

## Reporting a vulnerability

Do **not** open a public issue for a security problem.

1. **GitHub private reporting** (preferred):
   [report a vulnerability](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/security/advisories/new).
2. **Email** <james@honeybadgeruniverse.com> with the subject `[SECURITY] Time Warp Studio`.

Include what the vulnerability is and what it affects, how to reproduce it, the version or
commit, and any mitigation you know of.

| Stage | Target |
| --- | --- |
| Acknowledgement | 48 hours |
| Initial assessment | 5 business days |
| Fix or mitigation | 30 days, depending on severity |

You will be told the report arrived, kept informed while it is worked on, credited in the
release notes unless you prefer otherwise, and the fix ships as a patch release.

---

## What the surface is

Time Warp Studio is an offline-first desktop application. It ships no server component,
binds no port and listens on nothing. Three things in it reach outside the process, and
all three are deliberate:

| Reaches | What, and when |
| --- | --- |
| **A shell** | The embedded terminal, and only if you enable it in Settings. It runs your own login shell on a pseudo-terminal, with your privileges, in the current document's folder |
| **An audio device** | `SOUND` and `PLAY` write a WAV and hand it to `pw-play`, `paplay`, `aplay`, `ffplay` or `play` |
| **An AI service** | Only when you enable the assistant and configure an endpoint, and only when you press a button or turn on the opt-in suggested line. Off by default, with no endpoint, no discovery at startup and no account |

Nothing else opens a socket, starts a process or reads a device.

### The AI assistant

The assistant is the one optional network client in the tree. Its controls are
proportionate to what it sends:

- **Off until configured.** There is no bundled endpoint, model or account, and starting
  the application performs no network activity. Opening Assistant Settings asks a local
  endpoint for its model list, because that is an explicit act; a hosted endpoint is asked
  only when **Find models…** or **Test connection** is pressed.
- **Consent before a remote request.** A hosted endpoint is unusable until the checkbox in
  Assistant Settings has been ticked for it. A local endpoint (`localhost`, `127.0.0.1`,
  `::1` or a `.localhost` name) needs no consent because nothing leaves the machine.
- **Encrypted transport.** A hosted endpoint must use `https`; plain `http` is refused for
  a public address. A loopback service may use `http`, and so may a private-network service
  (RFC 1918, link-local, or a `.local`/`.lan` name) after the same explicit consent a
  hosted service needs; the dialog says that the traffic is unencrypted and readable on
  that network. There is no certificate-ignore switch, and a redirect is
  not followed at all, so a key is never forwarded to an address the user did not
  name.
- **A key is a secret.** `TIME_WARP_AI_API_KEY` wins over the settings file and is never
  written. A stored key goes to the freedesktop secret service when the build found
  `libsecret`, else to the settings file restricted to its owner. It is never logged,
  never shown, and is redacted from every error path. `TIME_WARP_AI_KEYRING` can refuse
  the system store.
- **Bounded context.** The program or selection is capped at 12,000 characters, the last
  run's output at 4,000, the conversation at twelve turns, and the reply by the configured
  ceiling. A request has a timeout and can be stopped.
- **Untrusted output.** A reply is text and is treated as such: rendered escaped, never
  executed, and inserted into a document only by an explicit **Insert** press, as one undo
  step. The model has no file, shell, debugger or tool access.
- **A stored conversation is opt-in.** It is written only when the user ticks the box, is
  restricted to its owner, and is deleted when the box is unticked.

The CLI (`time_warp_ai`) reads the same configuration. Typing a question there is the
consent for the endpoint it names or reads; nothing is sent by `check` or `config`.

What a *program* still cannot do is open a network connection. The assistant is part of
the application, not an engine command, and no language gains a socket.

### A program is not a sandbox

A program runs in the application's process, with your privileges. It is not a security
boundary, and the application never pretends it is one. Here is what a program can do, and the
fence around each:

- **Files.** BASIC's file channel (`OPEN`, `GET #`, `PUT #`) reads and writes what you
  can, but only inside **one directory**: the process's working directory, which is the
  document's folder when the application starts on a file and the launch directory otherwise. A
  name is resolved against it, `..` is followed and then checked, and a path that lands
  outside — including a sibling whose name merely starts the same way — is refused with
  `Path '…' escapes sandbox directory` (`resolve_confined_path` in
  `native/src/lang/basic_file_statements.cpp`, asserted by `lang_tests`). That is a fence
  around one directory, not a privilege boundary: a program can still overwrite anything
  inside it, and a program that can write files can still lose you one. Run programs you
  trust.
- **Device nodes, through an allow-list.** `SERIAL` and `PARALLEL`
  (`native/src/io/ports.cpp`) open raw POSIX devices only from a family list —
  `/dev/ttyUSB*`, `/dev/ttyACM*`, `/dev/ttyAMA*`, `/dev/serial/by-id/*`, `/dev/lp*`,
  `/dev/parport*` and the pseudo-terminals — plus any exact path added with
  `TIME_WARP_PORTS` (`:`-separated). Everything else is refused by the engine with a
  sentence the program prints: `/dev/mem`, a disk, `/etc/passwd`, a relative path and a
  `..` path are all refused, and `media_tests` asserts it.
- **SQL.** `SQL` statements reach the SQLite connection the Database panel has open, which
  is a file the user chose.
- **The clock.** `TIME$`, `DATE$` and `TIMER` read the local clock.
- **Its own lifetime.** A runaway program is stopped by the run budget rather than by the
  operating system: 2,000,000 statements or 10 seconds of wall clock, whichever comes
  first, in every engine (`native/include/timewarp/lang/interpreter.hpp`). It ends with a
  sentence in the console rather than a hung window, and **Stop** ends it sooner.

What a program cannot do: open a network connection, start a shell, read memory or a block
device, or leave the directory it was given.

### The application's own surface

- **The automation API** (`./api`, `native/src/api/`) speaks JSON-RPC 2.0 over stdin and
  stdout. It is not a server: it binds nothing, listens on nothing, and a caller has to
  start the process itself. A caller that can write to its stdin can already run programs on
  the machine, which is why there is no authentication layer pretending otherwise.
- **A standalone artifact** is the player binary with the program appended. It contains the
  program's source in plain bytes — `strings hello` finds it — because the program is
  interpreted and nothing is hidden. Send one only to somebody who may see its source.
- **The parity corpus** (`native/tests/golden/lang_corpus.json.gz`) is data: program text
  and the reference's answers, read by `make golden-check` and executed by the native
  engines only. It is development tooling and is not installed.

### Dependencies

C++20 with Qt 6 (Widgets, Core, Gui), SQLite, zlib for classroom bundles, and optionally
Qt Svg and Qt PrintSupport for drawing export and printing. The AI assistant needs Qt
Network and, where available, `libsecret`; a build without Network has no assistant at
all, and one without `libsecret` keeps the key in the settings file as described above. Linux
only. There is no interpreter at run time and no third-party runtime beyond Qt and SQLite;
keep them updated. `security.yml` scans the tree with Trivy on every push and weekly, and
uploads the result as SARIF, so a finding appears in the repository's Security tab rather
than in a log nobody reads.

### Secrets stay out of the repository

A `detect-secrets` pre-commit hook checks staged files against a committed baseline
(`.secrets.baseline`), so a credential pasted into a file fails the commit instead of being
pushed. If a secret does reach a commit, treat it as compromised: rotate it, then rewrite
the history that contains it — removing the file in a later commit does not remove it from
the repository.

---

## For users

- Run the application in an ordinary user account. Nothing here needs elevated privileges.
- Keep Qt, SQLite and the rest of the system updated.
- Load programs from sources you trust, and read a program before running it — the editor
  is right there.
- Add a device path with `TIME_WARP_PORTS` only if you know what is plugged into it.

## Acknowledgements

Contributors who responsibly disclose a vulnerability are acknowledged here, and in the
release notes for the fix, unless they prefer to remain anonymous.
