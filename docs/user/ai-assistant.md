# The AI assistant

The **Assistant** page in the right column has two halves. **Analysis** is the offline
assistant that ships with every build: it reads the program and never opens a socket.
**Ask** is optional and is off until you configure it. It can explain a program, find
what is wrong with it, comment it, rewrite it in another language, or write a new one
from a description, through a service you choose yourself.

There is no bundled model, no account, no default endpoint and no telemetry. Nothing on
the Ask page is sent until you press a button, and nothing in either half runs the
program you are asking about.

- [The three states](#the-three-states)
- [Using the Ask page](#using-the-ask-page)
- [Configuring a service](#configuring-a-service)
- [The key, and what is sent](#the-key-and-what-is-sent)
- [Local and online services](#local-and-online-services)
- [The suggested next line](#the-suggested-next-line)
- [Running it from a shell](#running-it-from-a-shell)
- [When it does not work](#when-it-does-not-work)
- [Where it is built](#where-it-is-built)

## The three states

The page names its state at the top, so the answer to "where is this text going?" is
never a guess.

| State | What it means |
| --- | --- |
| **Offline only** | No service is configured. **Analysis** works; **Ask** cannot send anything |
| **Local AI** | The endpoint is on this machine (Ollama, LM Studio, llama.cpp, vLLM). Nothing leaves the computer |
| **Online AI** | The endpoint is a hosted service. The question and the text beside it go to that service |

The state is decided from the endpoint's host, not from which preset was chosen, so a
custom endpoint on `localhost` is treated as local and a hosted endpoint reached by a
misremembered address is treated as online.

## Using the Ask page

The page is reached from **Tools > Show Assistant** (`Ctrl+Shift+T`) and then the **Ask**
tab, or from any of the **Tools** entries that name a question. The question box sends
with `Ctrl+Enter`; Enter alone is a new line.

| Control | What it does |
| --- | --- |
| The question box | Ask anything. `Ctrl+Enter` sends |
| **Explain** | What the program does, in the order it runs, for someone learning the language |
| **Fix** | Find the faults and return the corrected program, with the last run's errors in view |
| **Comment** | The program back with comments added and no behaviour changed |
| **Translate** | Type the target language in the box first, then press it |
| **Write** | Type what the program should do in the box first, then press it |
| **Diagnose** | About the last error or the selected console output, rather than the whole program |
| **Send** | Ask the question in the box |
| **Stop** | Abandon the request in flight |
| **Clear** | Forget the conversation so far |
| **Insert** | Put the answer's code into the editor at the cursor, replacing a selection, in one undo step |
| **Copy** | Put the whole answer on the clipboard |
| **Settings…** | The endpoint, the model, the key and the limits |

**Send the program** is ticked by default: the questions above are worth little without
the code. Untick it to ask a general question with nothing on screen going out. A
selection wins over the whole document, so selecting six lines and pressing **Explain**
is a question about six lines. The line under the tick says exactly what the next
request would carry, and to which host.

The panel keeps the last six exchanges so "and the same in Forth?" works. **Clear**
forgets them. Closing the application forgets them too unless **Keep the conversation
between sessions** is ticked in Assistant Settings: the turns are then written to
`~/.time_warp/assistant/conversation.json`, or under `TIME_WARP_DATA_DIR` when that is
set, readable only by its owner, capped at the same twelve turns the panel sends, and
deleted the moment the tick is removed. A damaged file is forgotten silently.

The same questions are in **Tools**, without keyboard shortcuts: a key pressed by
accident would spend a request. **Ask About the Last Error** starts from the run rather
than the program: the lines selected in the Console, else the last error the Errors tab
holds, else the last line the program printed. What the run said becomes the question,
and the program and the run's output ride along as evidence.

Answers stream. The partial answer is replaced as each piece arrives rather than logged
in fragments, and **Stop** ends a half-written one. A reply that finishes after it was
cancelled is dropped rather than reported as a failure.

**Insert takes the program out of the answer.** The longest fenced block is what goes
into the editor; a model that says "here is the fix" and then the code has both, and the
code is what the button means. When there is no fence at all, the whole reply is
inserted. Nothing is executed and nothing is applied silently: the text reaches the
editor first, where it can be read, and it is one undo step.

## Configuring a service

**Tools > Assistant Settings…** is the one place it is set up. The **Provider** dropdown
fills the protocol and the endpoint from a preset; the fields stay editable, so a service
that is not on the list is two lines away.

| Preset | Shape | Endpoint |
| --- | --- | --- |
| **OpenAI** | OpenAI-compatible | `https://api.openai.com/v1` |
| **DeepSeek** | OpenAI-compatible | `https://api.deepseek.com/v1` |
| **Anthropic** | Anthropic Messages | `https://api.anthropic.com/v1` |
| **Ollama (this machine)** | OpenAI-compatible | `http://localhost:11434/v1` |
| **LM Studio (this machine)** | OpenAI-compatible | `http://localhost:1234/v1` |
| **OpenRouter** | OpenAI-compatible | `https://openrouter.ai/api/v1` |
| **Custom endpoint** | whichever you pick | the fields as you left them |

DeepSeek is a preset rather than a protocol because it speaks the OpenAI-compatible shape:
the *protocol* is how a request is built, and the *provider* is who receives it. Only two
protocols exist — OpenAI-compatible and Anthropic — and every other service, including a
server on your own machine, uses one of them.

No model name is baked into a preset. Vendors retire identifiers, so the dialog discovers
them instead.

| Field | What it means |
| --- | --- |
| **Protocol** | `OpenAI-compatible` posts to `/chat/completions` with a bearer token; `Anthropic` posts to `/messages` with `x-api-key` |
| **Endpoint** | The whole prefix, version path included. The protocol's own path is appended, and an endpoint that already names it is used as written |
| **Model** | The name the service knows it by. **Find models…** fills the list from the endpoint |
| **API key** | See below. A server on this machine usually needs none |
| **I understand the program is sent to this service** | Required before a remote endpoint is used. A local endpoint needs no consent because nothing leaves the machine |
| **Reply ceiling** | The longest reply, in tokens. The field accepts 16 to 32768; the default is 1024 |
| **Temperature** | 0 is repeatable, 2 is inventive; the field accepts 0 to 2 |
| **Give up after** | The request timeout, in seconds; the field accepts 5 to 600 |
| **Send the current program by default** | What the Ask page's tick starts from |
| **Keep the conversation between sessions** | Off, a conversation dies with the window. On, it is kept in the data directory and deleted when this is unticked |
| **Suggest the next line in the editor** | Off, nothing is sent while you type. On, a pause in typing asks for the next line and shows it as ghost text |

**Find models…** asks the endpoint what it can run — `GET {base}/models`, the one
discovery call both request shapes share — and offers the answer in a dropdown. A server
on this machine is asked automatically when the dialog opens **and no model is named**,
because the names a local server has are whatever was pulled last week. A service that
does not implement the call answers with nothing, and the dialog says to type the name
instead.

**Test connection** sends one short question and reports what came back, with the model's
own answer. It is the fastest way to tell a wrong key from a wrong endpoint from a retired
model name.

Opening the settings dialog is a deliberate act, so the local-endpoint discovery it
performs is a request you asked for. Starting the application performs none: it reads the
settings file and stops.

## The key, and what is sent

A key is a secret. Three things follow, and all three are deliberate.

- **`TIME_WARP_AI_API_KEY` wins over anything stored.** Export it and leave the field
  empty and the key is never written anywhere. This is the right answer for a shared
  machine.
- **Keeping the key is your choice.** With **Keep the key on this machine** unticked the
  key is used for that session and *removed* from the settings file, so a saved
  configuration can be handed to another machine without the secret in it.
- **A stored key goes in the operating system's own store where there is one.** That is
  the freedesktop secret service, when the build found `libsecret`. A build or a machine
  without it keeps the key in the settings file, restricted to its owner, and the settings
  dialog names the store it would use. The choice is `TIME_WARP_AI_KEYRING`: `file`
  refuses the system store, `system` asks for it, and a build that has none answers
  `file` either way rather than pretending.

The key is never logged, never shown in a message, and stripped from anything a service
sends back — a proxy that echoes the request in an error still cannot put the key in the
status bar. There is no "ignore the certificate" switch, and a redirect is not followed at all:
a key is never forwarded to an address you did not name. A service that redirects is
reported, and the final address is what belongs in the endpoint field.

The environment variables that override the stored configuration:

| Variable | Overrides |
| --- | --- |
| `TIME_WARP_AI_API_KEY` | The key |
| `TIME_WARP_AI_BASE_URL` | The endpoint |
| `TIME_WARP_AI_MODEL` | The model |
| `TIME_WARP_AI_PROTOCOL` | `openai` or `anthropic` |
| `TIME_WARP_AI_ENABLED` | `1`/`0`: whether the assistant is on |
| `TIME_WARP_AI_KEYRING` | `file` or `system`: where a stored key lives |

### What exactly leaves the machine

One request contains:

- your question, or the instruction a quick-action button stands for;
- the current document, or the selected lines, when **Send the program** is ticked;
- the document's file name and its language;
- for **Fix** and **Diagnose**, what the last run printed and any errors it reported;
- the last six exchanges of the conversation;
- with inline suggestions on, the document up to the caret, when typing pauses.

Nothing else. No other tab, no other file, no path, no list of what you have open, no
telemetry, no version of this application beyond the request itself.

**The program is capped at 12,000 characters.** A larger document is cut at that point
and the model is told so in the text it receives. The same cap applies to a selection and
to the text sent for an inline suggestion. The last run's output is cut to its last 4,000
characters. The conversation is capped at twelve turns. The reply is capped by the
**Reply ceiling**, the request by **Give up after**, and any service claim about usage is
shown as the service's own count rather than invented.

**The selected lines win.** If a selection exists, the request carries the selection
*instead of* the document.

## Local and online services

`Ollama (this machine)` and `LM Studio (this machine)` point at `localhost`: with either
of those nothing leaves the computer at all, which is the configuration to recommend to a
classroom with no network policy for sending student work anywhere. The page decides
which note to show by looking at the endpoint's host — `localhost`, `127.0.0.1`, `::1`
or anything ending in `.localhost` — and never by remembering which preset was chosen, so
a custom endpoint on this machine gets the same sentence.

A hosted endpoint must use `https`; plain `http` is refused there, so a key and a program
are never sent across the internet in clear text. Two exceptions are allowed and both say
so: a service on this machine, whose traffic does not leave it, and a private-network
service such as a Mac Studio running Ollama on the same LAN as a Linux VM. The second
still needs the consent box, and the dialog says that its traffic is unencrypted and
readable by anyone on that network.

A remote endpoint is also not usable until the consent box in Assistant Settings has been
ticked for it. Changing the endpoint asks again, rather than inheriting a consent given to
a different service.

## The suggested next line

With **Suggest the next line in the editor** ticked, a pause in typing (700 milliseconds)
asks the endpoint for the next few lines of the document up to the caret and shows the
first of them as dimmed text after the cursor. **Tab** takes it, **Esc** refuses it, and
any other key dismisses it and is typed as usual.

It is off unless you turn it on, it never competes with the local word list (the
suggestion is not asked for while that popup is open), and an answer that arrives after
the text before the caret changed is dropped rather than pasted after the wrong line. It
has a client of its own, so a suggestion cannot cancel an answer you are reading. A
failure is silent: a suggestion that does not arrive is not something the reader can act
on.

## Running it from a shell

`time_warp_ai` is the same library with no window. It reads the configuration the IDE
wrote, and it is the quickest way to answer "does this key work?":

```bash
time_warp_ai check
time_warp_ai config
time_warp_ai explain --file Examples/logo/mandala.logo
time_warp_ai ask "why does this draw nothing?" --file prog.bas
time_warp_ai write "a number guessing game" --language BASIC
```

| Command | What it answers |
| --- | --- |
| `check` | Whether the assistant is configured, and what is missing when it is not |
| `config` | The provider, protocol, endpoint and model — never the key |
| `models` | The models the endpoint can run, one per line (or `--json`) |
| `ask` | Answer a question about a program |
| `explain` | Explain a program |
| `fix` | Find and correct faults |
| `comment` | Comment a program without changing it |
| `translate` | Rewrite a program, naming the target language in the words |
| `write` | Write a new program from a description |

`--file -` reads the program from standard input. `--language`, `--model`, `--base-url`,
`--protocol`, `--max-tokens` and `--timeout` override the stored configuration for one
run, and `--no-context` sends no program at all. Typing a question is the consent for the
endpoint named on the command line or in the configuration it reads.

`--json PATH` writes a machine report; `--json -` writes it to standard output *instead*
of the answer, so one stream carries one thing. The answer itself goes to standard output
alone, so a pipeline can have it; messages a person reads go to standard error. `check`
exits 1 when the assistant is not configured, and a failed request exits 1 with `❌` and a
sentence.

## When it does not work

Every sentence below is one the code produces, shown in the page's status line and, for a
network failure, in the conversation as well.

**Before anything is sent**

| What you see | What to do |
| --- | --- |
| `❌ the assistant is switched off` | Tick **Use the AI assistant** in Assistant Settings |
| `❌ no endpoint is configured` | Choose a preset, or type the base URL |
| `❌ the endpoint must be an http or https address` | The endpoint needs its scheme and a host |
| `❌ no model is named` | Fill in **Model**, or pick one with **Find models…** |
| `❌ a remote endpoint must use https …` | Change the scheme, or point at a server on this machine |
| `❌ the endpoint has not been approved …` | Tick the consent box in Assistant Settings |

**The service said no**

| What you see | What to do |
| --- | --- |
| `❌ the service rejected the request: …` | Usually a field the service does not accept. The words after the colon are the service's own |
| `❌ the key was rejected — check the key and that it belongs to this endpoint` | A key for one vendor will not work at another vendor's URL |
| `❌ the endpoint was not found — the base URL should end at the version path …` | The base URL should end at the version path, not at the bare domain and not at the whole `/chat/completions` |
| `❌ the program is too large for this model` | Select the part you are asking about; a selection replaces the document |
| `❌ the service is rate-limiting requests — wait a moment and try again` | Wait, or use a smaller model |
| `❌ the service reported an internal error` | The service's fault, not the configuration's |
| `❌ the service returned no text` | A successful exchange with an empty answer, such as a refusal |
| `❌ the service did not answer with JSON` | The endpoint is not the API it was taken for |

**The request never arrived**

| What you see | What to do |
| --- | --- |
| `❌ the connection was refused — is the server running?` | Start Ollama or LM Studio, then try again |
| `❌ the host could not be found — check the endpoint address` | The address is wrong, or this machine has no DNS |
| `❌ the request timed out — the service did not answer in time` | Raise **Give up after**, or the service is busy |
| `❌ the TLS handshake failed — the endpoint's certificate could not be verified` | A proxy or an expired certificate. There is no "ignore the certificate" switch, deliberately |
| `❌ the proxy refused the connection` | The proxy settings, or the credentials it wants |
| `❌ the network request failed` | No route to the service: a firewall, or a machine that is offline |

A failed request leaves `time_warp_ai` with status 1 and the same sentence on standard
error, so a script does not need to parse the page to find out what happened.

## Where it is built

| Part | Where |
| --- | --- |
| Configuration, prompts and the client | `native/include/timewarp/ai/config.hpp`, `native/src/ai/config.cpp`, `native/include/timewarp/ai/prompt.hpp`, `native/src/ai/prompt.cpp`, `native/include/timewarp/ai/client.hpp`, `native/src/ai/client.cpp` |
| The stored conversation | `native/include/timewarp/ai/history.hpp`, `native/src/ai/history.cpp` |
| Where the key lives | `native/include/timewarp/ai/keyring.hpp`, `native/src/ai/keyring.cpp` |
| The Ask page | `native/include/timewarp/ui/ai_panel.hpp`, `native/src/ui/ai_panel.cpp` |
| The settings dialog | `native/include/timewarp/ui/ai_settings.hpp`, `native/src/ui/ai_settings.cpp` |
| The command | `native/tools/ai_cli.cpp` |
| The suites | `native/tests/ai_tests.cpp`, `native/tests/ai_client_tests.cpp`, `native/tests/assistant_tests.cpp` |

The library is `timewarp::ai`, built when Qt's Network module is present. A Qt without
Network does not get a broken assistant: it does not get the Ask page, the AI menu entries
or the command at all, because a client with no transport is not a smaller feature. The
browser build omits it for the same reason: a page that ships an API key in a browser is
not an assistant this project will ship.

What a real model says is not a property of this program and is not asserted by any test.
The suites prove that the request is well formed, that the reply is read, and that a
failure reaches the reader as a sentence.

## Flatpak network access

The Flatpak runs offline by default. To use a local server such as Ollama or a
hosted provider, close Studio and start one session with network access.

```sh
flatpak run --share=network org.honeybadger.TimeWarpUniverse
```

This grants network access to the whole application for that session. The
assistant still needs configuration. Launch normally to return to offline use.
