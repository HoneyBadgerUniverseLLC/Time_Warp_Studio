// SPDX-License-Identifier: MIT
//
// Adapted from Time Warp Studio 24.0.0 (commit 1da96f1), Copyright (c) 2025
// Honey Badger Universe. See docs/maintainer/studio-35/ULTIMATE-ACCEPTANCE.md.
//
// The AI assistant's configuration and prompts.
//
// Nothing here touches a network: the configuration and the prompt are pure
// functions, so the rules about what a request needs, where a key lives, what is
// sent and how an answer is cut out of a reply are asserted without a socket. The
// transport itself is `ai_client_tests`.

#include <cstdio>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include "check.hpp"
#include "timewarp/ai/config.hpp"
#include "timewarp/ai/history.hpp"
#include "timewarp/ai/keyring.hpp"
#include "timewarp/ai/prompt.hpp"
#include "timewarp/lang/registry.hpp"

namespace {

using timewarp::ai::Config;
using timewarp::ai::Context;
using timewarp::ai::Conversation;
using timewarp::ai::Message;
using timewarp::ai::Protocol;
using timewarp::ai::Task;

void announce(const char* name) {
    std::printf("-- %s\n", name);
    std::fflush(stdout);
}

/// A configuration that is usable without a network or a key.
Config example_config() {
    Config config;
    config.enabled = true;
    config.base_url = QStringLiteral("https://api.deepseek.com/v1");
    config.model = QStringLiteral("deepseek-chat");
    // A remote endpoint needs the consent the settings dialog asks for; a test that
    // is not about consent says yes here, once.
    config.consented = true;
    return config;
}


// -- configuration ---------------------------------------------------------

void test_base_url_validation() {
    announce("config: the endpoint is an http address");
    TW_CHECK(timewarp::ai::valid_base_url(QStringLiteral("https://api.openai.com/v1")));
    TW_CHECK(timewarp::ai::valid_base_url(QStringLiteral("http://localhost:11434/v1")));
    TW_CHECK(timewarp::ai::valid_base_url(QStringLiteral("https://api.deepseek.com/v1/")));
    // Anything that is not a place a request can go is refused before the socket,
    // so the settings dialog can say so while the user is typing.
    TW_CHECK(!timewarp::ai::valid_base_url(QString{}));
    TW_CHECK(!timewarp::ai::valid_base_url(QStringLiteral("api.openai.com")));
    TW_CHECK(!timewarp::ai::valid_base_url(QStringLiteral("file:///etc/passwd")));
    TW_CHECK(!timewarp::ai::valid_base_url(QStringLiteral("https://")));
}

void test_endpoint_assembly() {
    announce("config: endpoint");
    Config openai = example_config();
    TW_CHECK_EQ(timewarp::ai::endpoint_url(openai),
                QStringLiteral("https://api.deepseek.com/v1/chat/completions"));

    Config anthropic = example_config();
    anthropic.protocol = Protocol::Anthropic;
    anthropic.base_url = QStringLiteral("https://api.anthropic.com/v1/");
    TW_CHECK_EQ(timewarp::ai::endpoint_url(anthropic),
                QStringLiteral("https://api.anthropic.com/v1/messages"));

    // A base URL that already names the path is used as written: appending it again
    // is the 404 nobody can explain.
    Config whole = example_config();
    whole.base_url = QStringLiteral("https://example.test/v1/chat/completions");
    TW_CHECK_EQ(timewarp::ai::endpoint_url(whole),
                QStringLiteral("https://example.test/v1/chat/completions"));
}

void test_protocol_keys() {
    announce("config: protocol names");
    TW_CHECK_EQ(timewarp::ai::protocol_key(Protocol::OpenAi), QStringLiteral("openai"));
    TW_CHECK_EQ(timewarp::ai::protocol_key(Protocol::Anthropic), QStringLiteral("anthropic"));
    TW_CHECK(timewarp::ai::protocol_from_key(QStringLiteral("OpenAI")) == Protocol::OpenAi);
    TW_CHECK(timewarp::ai::protocol_from_key(QStringLiteral("anthropic")) ==
             Protocol::Anthropic);
    TW_CHECK(timewarp::ai::protocol_from_key(QStringLiteral("claude")) ==
             Protocol::Anthropic);
    TW_CHECK(!timewarp::ai::protocol_from_key(QStringLiteral("smoke-signals")).has_value());
    TW_CHECK(timewarp::ai::presets().size() >= 4);
}

void test_presets_name_an_endpoint_not_a_model() {
    announce("config: presets name an endpoint, never a model");
    const QList<timewarp::ai::Preset> presets = timewarp::ai::presets();
    const timewarp::ai::Preset* deepseek = nullptr;
    for (const timewarp::ai::Preset& preset : presets) {
        // A preset that names an unreachable address, or the whole protocol path,
        // would fail only when a user clicked Test. Both are assertable here.
        TW_CHECK(timewarp::ai::valid_base_url(preset.base_url));
        TW_CHECK(!preset.base_url.endsWith(QStringLiteral("/chat/completions")));
        TW_CHECK(!preset.base_url.endsWith(QStringLiteral("/messages")));
        if (preset.name == QStringLiteral("DeepSeek")) {
            deepseek = &preset;
        }
    }
    TW_CHECK(deepseek != nullptr);
    if (deepseek != nullptr) {
        // DeepSeek is a *provider*, not a wire format: it speaks the
        // OpenAI-compatible shape, and that is why the enum did not grow.
        TW_CHECK(deepseek->protocol == Protocol::OpenAi);
        TW_CHECK_EQ(deepseek->base_url, QStringLiteral("https://api.deepseek.com/v1"));
    }

    Config config = example_config();
    TW_CHECK_EQ(timewarp::ai::provider_name(config), QStringLiteral("DeepSeek"));
    TW_CHECK(timewarp::ai::summary(config).contains(QStringLiteral("DeepSeek")));
    config.base_url = QStringLiteral("https://example.test/v1");
    TW_CHECK_EQ(timewarp::ai::provider_name(config), QStringLiteral("custom endpoint"));
}

void test_readiness() {
    announce("config: what a request needs");
    QString why;
    Config config = example_config();
    TW_CHECK(timewarp::ai::ready(config, &why));
    TW_CHECK(why.isEmpty());

    Config off = example_config();
    off.enabled = false;
    TW_CHECK(!timewarp::ai::ready(off, &why));
    TW_CHECK(why.contains(QStringLiteral("switched off")));

    Config no_model = example_config();
    no_model.model.clear();
    TW_CHECK(!timewarp::ai::ready(no_model, &why));
    TW_CHECK(why.contains(QStringLiteral("model")));

    Config bad_url = example_config();
    bad_url.base_url = QStringLiteral("api.deepseek.com");
    TW_CHECK(!timewarp::ai::ready(bad_url, &why));
    TW_CHECK(why.contains(QStringLiteral("http")));

    // A local server needs no key and no separate consent, and demanding either
    // would shut out the one configuration that keeps the program on the machine.
    Config local = example_config();
    local.base_url = QStringLiteral("http://localhost:11434/v1");
    local.consented = false;
    TW_CHECK(timewarp::ai::ready(local, &why));
}

// A remote service receives the text, so a tick in the one dialog that names the
// endpoint is what authorises it. This is the difference between a feature that is
// configured and a feature that is consented to.
void test_a_remote_endpoint_needs_consent() {
    announce("config: a remote endpoint is consented to");
    Config remote = example_config();
    remote.consented = false;
    QString why;
    TW_CHECK(!timewarp::ai::ready(remote, &why));
    TW_CHECK(why.contains(QStringLiteral("approved")));
    TW_CHECK(timewarp::ai::is_local_endpoint(remote) == false);

    remote.consented = true;
    TW_CHECK(timewarp::ai::ready(remote, &why));
}

// A remote service is never spoken to over plain http; a server on this machine is
// the one exception, and the dialog says that its traffic is unencrypted.
void test_plain_http_is_refused_remotely() {
    announce("config: https for a remote endpoint");
    Config remote = example_config();
    remote.base_url = QStringLiteral("http://api.deepseek.com/v1");
    QString why;
    TW_CHECK(!timewarp::ai::ready(remote, &why));
    TW_CHECK(why.contains(QStringLiteral("https")));

    Config local = example_config();
    local.base_url = QStringLiteral("http://127.0.0.1:8080/v1");
    TW_CHECK(timewarp::ai::ready(local, &why));
}

// A Mac Studio running Ollama on the same LAN as a Linux VM is a real
// configuration, and it is plain http. It is allowed because it is a private
// address, and only with the same consent a hosted service needs: the text leaves
// the computer even though it does not leave the network.
void test_a_private_network_endpoint_is_allowed_with_consent() {
    announce("config: a private-network endpoint is a known exception");
    Config lan = example_config();
    lan.base_url = QStringLiteral("http://192.168.1.50:11434/v1");
    lan.consented = false;
    TW_CHECK(timewarp::ai::is_private_network_endpoint(lan));
    TW_CHECK(!timewarp::ai::is_local_endpoint(lan));
    QString why;
    TW_CHECK(!timewarp::ai::ready(lan, &why));
    TW_CHECK(why.contains(QStringLiteral("approved")));
    lan.consented = true;
    TW_CHECK(timewarp::ai::ready(lan, &why));

    Config mdns = example_config();
    mdns.base_url = QStringLiteral("http://mac-studio.local:11434/v1");
    TW_CHECK(timewarp::ai::is_private_network_endpoint(mdns));
    TW_CHECK(timewarp::ai::ready(mdns, &why));

    Config ten = example_config();
    ten.base_url = QStringLiteral("http://10.0.0.2/v1");
    TW_CHECK(timewarp::ai::is_private_network_endpoint(ten));
    Config one_seventy_two = example_config();
    one_seventy_two.base_url = QStringLiteral("http://172.16.4.9/v1");
    TW_CHECK(timewarp::ai::is_private_network_endpoint(one_seventy_two));
    Config link_local = example_config();
    link_local.base_url = QStringLiteral("http://169.254.10.1/v1");
    TW_CHECK(timewarp::ai::is_private_network_endpoint(link_local));

    Config public_http = example_config();
    public_http.base_url = QStringLiteral("http://example.com/v1");
    TW_CHECK(!timewarp::ai::is_private_network_endpoint(public_http));
    TW_CHECK(!timewarp::ai::ready(public_http, &why));
    TW_CHECK(why.contains(QStringLiteral("https")));
}

void test_saved_configuration_round_trip() {
    announce("config: the settings file");
    QSettings{}.clear();

    Config config = example_config();
    config.api_key = QStringLiteral("sk-test-123456");
    config.max_tokens = 2048;
    config.timeout_seconds = 30;
    config.temperature = 0.2;
    config.send_document = false;
    config.remember_conversation = true;
    config.inline_suggestions = true;
    timewarp::ai::save(config);

    const Config loaded = timewarp::ai::load();
    TW_CHECK(loaded.enabled);
    TW_CHECK_EQ(loaded.base_url, QStringLiteral("https://api.deepseek.com/v1"));
    TW_CHECK_EQ(loaded.model, QStringLiteral("deepseek-chat"));
    TW_CHECK_EQ(loaded.api_key, QStringLiteral("sk-test-123456"));
    TW_CHECK_EQ(loaded.max_tokens, 2048);
    TW_CHECK_EQ(loaded.timeout_seconds, 30);
    TW_CHECK(loaded.temperature > 0.19 && loaded.temperature < 0.21);
    TW_CHECK(!loaded.send_document);
    // Both are off unless asked for: one writes the program to a file, the other
    // sends while you type.
    TW_CHECK(loaded.remember_conversation);
    TW_CHECK(loaded.inline_suggestions);
    TW_CHECK(loaded.consented);
    TW_CHECK(!Config{}.remember_conversation);
    TW_CHECK(!Config{}.inline_suggestions);
    TW_CHECK(!Config{}.consented);

    // "Do not keep the key" means remove the one that is there: unticking the box
    // must not leave the secret on disk with the dialogue saying otherwise.
    Config forgetful = loaded;
    forgetful.store_key = false;
    timewarp::ai::save(forgetful);
    TW_CHECK(timewarp::ai::load().api_key.isEmpty());
    // ... and the rest of the configuration survives that.
    TW_CHECK_EQ(timewarp::ai::load().model, QStringLiteral("deepseek-chat"));

    timewarp::ai::save(config);
    timewarp::ai::clear_stored_key();
    TW_CHECK(timewarp::ai::load().api_key.isEmpty());
    TW_CHECK_EQ(timewarp::ai::load().model, QStringLiteral("deepseek-chat"));

    // Nonsense in the file is clamped rather than honoured.
    QSettings settings;
    settings.setValue(QLatin1String{timewarp::ai::kSettingMaxTokens}, 999999);
    settings.setValue(QLatin1String{timewarp::ai::kSettingTimeoutSeconds}, 1);
    settings.setValue(QLatin1String{timewarp::ai::kSettingTemperature}, 9.5);
    settings.sync();
    const Config clamped = timewarp::ai::load();
    TW_CHECK(clamped.max_tokens <= 32768);
    TW_CHECK(clamped.timeout_seconds >= 5);
    TW_CHECK(clamped.temperature <= 2.0);
    QSettings{}.clear();
    QSettings{}.sync();
}

// The conversation is a session unless the user says otherwise. When they do say
// otherwise it is one file, capped, restricted to its owner, and forgetfulness
// rather than an error when it is damaged -- a learner does not need a message about
// a JSON file they never opened.
void test_the_conversation_store() {
    announce("history: the stored conversation");
    QTemporaryDir directory;
    TW_CHECK(directory.isValid());
    const timewarp::ai::ConversationStore store{directory.path()};
    TW_CHECK_EQ(store.path(),
                QDir{directory.path()}.filePath(QStringLiteral("conversation.json")));
    TW_CHECK(store.load().isEmpty());

    QList<Message> turns;
    turns.append(Message{QStringLiteral("user"), QStringLiteral("10 PRINT \"HI\"")});
    turns.append(Message{QStringLiteral("assistant"), QStringLiteral("It prints HI.")});
    TW_CHECK(store.save(turns));
    const QList<Message> loaded = store.load();
    TW_CHECK_EQ(loaded.size(), 2);
    if (loaded.size() == 2) {
        TW_CHECK_EQ(loaded.at(0).role, QStringLiteral("user"));
        TW_CHECK_EQ(loaded.at(0).content, QStringLiteral("10 PRINT \"HI\""));
        TW_CHECK_EQ(loaded.at(1).role, QStringLiteral("assistant"));
    }
    // The program text is the user's: nobody else on the machine reads it.
    const QFile::Permissions permissions = QFile::permissions(store.path());
    TW_CHECK(permissions.testFlag(QFile::ReadOwner));
    TW_CHECK(!permissions.testFlag(QFile::ReadGroup));
    TW_CHECK(!permissions.testFlag(QFile::ReadOther));

    // A long session keeps its newest turns and no more: twelve, the same number the
    // panel sends, so the file never holds a program nothing would use.
    QList<Message> many;
    for (int index = 0; index < 40; ++index) {
        many.append(Message{index % 2 == 0 ? QStringLiteral("user")
                                           : QStringLiteral("assistant"),
                            QStringLiteral("turn %1").arg(index)});
    }
    TW_CHECK(store.save(many));
    const QList<Message> capped = store.load();
    TW_CHECK_EQ(capped.size(), timewarp::ai::kStoredTurns);
    TW_CHECK_EQ(capped.last().content, QStringLiteral("turn 39"));

    // A file that is not what this writes is forgotten, not reported.
    QFile damaged{store.path()};
    TW_CHECK(damaged.open(QIODevice::WriteOnly));
    damaged.write("this is not json");
    damaged.close();
    TW_CHECK(store.load().isEmpty());
    // ... and a role this program would never send does not get read back either.
    TW_CHECK(damaged.open(QIODevice::WriteOnly));
    damaged.write(R"({"turns":[{"role":"system","content":"x"},)"
                  R"({"role":"user","content":"kept"}]})");
    damaged.close();
    const QList<Message> filtered = store.load();
    TW_CHECK_EQ(filtered.size(), 1);
    if (!filtered.isEmpty()) {
        TW_CHECK_EQ(filtered.first().content, QStringLiteral("kept"));
    }

    store.clear();
    TW_CHECK(store.load().isEmpty());
    // Clearing twice is not an error: the panel does it whenever the switch is
    // turned off, whether or not anything was kept.
    store.clear();
}

// Where a key lives, and the switch that decides it. Without a platform store this
// build keeps the key in the file, which is what every other case here assumes; the
// variable is honoured in both directions so a user can refuse the system store (and
// a test can refuse it without asking).
void test_the_keyring_is_a_seam() {
    announce("config: where the key lives");
    TW_CHECK_EQ(timewarp::ai::keyring_name(timewarp::ai::KeyRing::File),
                QStringLiteral("the settings file, restricted to its owner"));
    TW_CHECK(!timewarp::ai::keyring_name(timewarp::ai::KeyRing::System).isEmpty());

    qputenv("TRANSWARP_AI_KEYRING", "system");
    const timewarp::ai::KeyRing asked = timewarp::ai::available_keyring();
    // A build without a store answers File even when asked for the system one: a
    // configuration that cannot be honoured is reported, not pretended.
    TW_CHECK(asked == timewarp::ai::KeyRing::System ||
             asked == timewarp::ai::KeyRing::File);
    qputenv("TRANSWARP_AI_KEYRING", "file");
    TW_CHECK(timewarp::ai::available_keyring() == timewarp::ai::KeyRing::File);
    // A file-backed build reads nothing from a store it does not have, and says so
    // rather than answering with a secret from somewhere else.
    TW_CHECK(timewarp::ai::keyring_read(QStringLiteral("assistant")).isEmpty());

    // Asked for the system store, a key still round-trips: either the store took it
    // or the file did, and no caller can tell the difference -- which is the whole
    // point of the seam. On a machine whose store refuses (no daemon, no unlocked
    // keyring) this asserts the fallback; on one whose store works it asserts the
    // store.
    qputenv("TRANSWARP_AI_KEYRING", "system");
    Config keyed = example_config();
    keyed.api_key = QStringLiteral("sk-keyring-probe");
    timewarp::ai::save(keyed);
    TW_CHECK_EQ(timewarp::ai::load().api_key, QStringLiteral("sk-keyring-probe"));
    timewarp::ai::clear_stored_key();
    TW_CHECK(timewarp::ai::load().api_key.isEmpty());
    qputenv("TRANSWARP_AI_KEYRING", "file");
}

void test_environment_wins() {
    announce("config: the environment wins");
    const QByteArray had_key = qgetenv(timewarp::ai::kEnvApiKey);
    const QByteArray had_url = qgetenv(timewarp::ai::kEnvBaseUrl);
    const QByteArray had_model = qgetenv(timewarp::ai::kEnvModel);

    QSettings{}.clear();
    Config config = example_config();
    config.api_key = QStringLiteral("stored-key");
    timewarp::ai::save(config);
    qputenv(timewarp::ai::kEnvApiKey, "exported-key");
    qputenv(timewarp::ai::kEnvBaseUrl, "http://localhost:1234/v1");
    qputenv(timewarp::ai::kEnvModel, "test-model");
    TW_CHECK_EQ(timewarp::ai::effective_key(config), QStringLiteral("exported-key"));
    const Config from_environment = timewarp::ai::load();
    TW_CHECK_EQ(from_environment.base_url, QStringLiteral("http://localhost:1234/v1"));
    TW_CHECK_EQ(from_environment.model, QStringLiteral("test-model"));
    // The stored key is *not* copied into the loaded configuration: `save()` of the
    // loaded record must not write the exported key to disk.
    TW_CHECK_EQ(from_environment.api_key, QStringLiteral("stored-key"));

    config.api_key.clear();
    TW_CHECK_EQ(timewarp::ai::effective_key(config), QStringLiteral("exported-key"));

    QSettings{}.clear();
    const auto restore = [&](const char* name, const QByteArray& value) {
        if (value.isEmpty()) {
            qunsetenv(name);
        } else {
            qputenv(name, value);
        }
    };
    restore(timewarp::ai::kEnvApiKey, had_key);
    restore(timewarp::ai::kEnvBaseUrl, had_url);
    restore(timewarp::ai::kEnvModel, had_model);
}

void test_redaction() {
    announce("config: a key cannot reach a message");
    const QString key = QStringLiteral("sk-secret-value");
    TW_CHECK_EQ(timewarp::ai::redact(QStringLiteral("rejected sk-secret-value here"), key),
                QStringLiteral("rejected *** here"));
    // No key, nothing to strip, and no accidental corruption of the message.
    TW_CHECK_EQ(timewarp::ai::redact(QStringLiteral("nothing to hide"), QString{}),
                QStringLiteral("nothing to hide"));
    // Every occurrence, not the first.
    TW_CHECK_EQ(timewarp::ai::redact(QStringLiteral("a b a b"), QStringLiteral("a b")),
                QStringLiteral("*** ***"));
    // The summary says a key exists without saying what it is.
    Config config = example_config();
    config.api_key = key;
    TW_CHECK(!timewarp::ai::summary(config).contains(key));
    TW_CHECK(timewarp::ai::summary(config).contains(QStringLiteral("key saved")));
}

// -- prompts ---------------------------------------------------------------

void test_system_prompt_names_the_languages() {
    announce("prompt: the assistant is told what this IDE runs");
    const QString system = timewarp::ai::system_prompt();
    // Read from the language table rather than a second list: a language added
    // there must fail here, where somebody can fix the prompt, rather than puzzling
    // a learner whose model answers in the wrong one.
    for (const timewarp::lang::LanguageRow& row : timewarp::lang::kLanguageTable) {
        const QString display =
            QString::fromUtf8(row.display.data(), static_cast<int>(row.display.size()));
        const QString key =
            QString::fromLatin1(row.key.data(), static_cast<int>(row.key.size()));
        TW_CHECK(system.contains(display));
        TW_CHECK(system.contains(key));
    }
    // The machine that moved to its own project is not advertised here.
    TW_CHECK(!system.contains(QStringLiteral("CHIP-8")));
    TW_CHECK(!system.contains(QStringLiteral("HB-1")));
    TW_CHECK(system.contains(QStringLiteral("Turtle")));
    TW_CHECK(system.contains(QStringLiteral("REPEAT")));
    TW_CHECK(system.contains(QStringLiteral("fenced block")));
}

void test_prompt_explain_carries_the_program() {
    announce("prompt: explain sends the program once");
    Context context;
    context.language = QStringLiteral("Logo");
    context.file_name = QStringLiteral("mandala.logo");
    context.source = QStringLiteral("REPEAT 8 [FD 40 RT 45]\n");
    const Conversation conversation =
        timewarp::ai::build_prompt(Task::Explain, context, QString{});
    TW_CHECK_EQ(conversation.system, timewarp::ai::system_prompt());
    TW_CHECK_EQ(conversation.messages.size(), 1);
    const QString text = conversation.messages.at(0).content;
    TW_CHECK_EQ(conversation.messages.at(0).role, QStringLiteral("user"));
    TW_CHECK(text.contains(QStringLiteral("Explain")));
    TW_CHECK(text.contains(QStringLiteral("```logo")));
    TW_CHECK(text.contains(QStringLiteral("mandala.logo")));
    TW_CHECK(text.contains(QStringLiteral("REPEAT 8 [FD 40 RT 45]")));
}

void test_prompt_selection_wins_over_the_document() {
    announce("prompt: a selection is what the question is about");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.source = QStringLiteral("10 PRINT \"A\"\n20 PRINT \"B\"\n");
    context.selection = QStringLiteral("20 PRINT \"B\"");
    const Conversation conversation =
        timewarp::ai::build_prompt(Task::Question, context, QStringLiteral("what does this do?"));
    const QString text = conversation.messages.at(0).content;
    TW_CHECK(text.contains(QStringLiteral("Selected lines")));
    TW_CHECK(text.contains(QStringLiteral("what does this do?")));
    TW_CHECK(!text.contains(QStringLiteral("10 PRINT")));
}

void test_prompt_fix_carries_the_last_run() {
    announce("prompt: fix sends what the run said");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.source = QStringLiteral("10 PRNT \"HI\"\n");
    context.last_output = QStringLiteral("❌ line 10: PRNT is not a command");
    const QString text = timewarp::ai::build_prompt(Task::Fix, context, QString{}).messages
                             .at(0)
                             .content;
    TW_CHECK(text.contains(QStringLiteral("last run reported")));
    TW_CHECK(text.contains(QStringLiteral("PRNT is not a command")));
    // The emoji prefix is the application's own convention and is not something the
    // model should be imitating.
    TW_CHECK(text.contains(QStringLiteral("Find what is wrong")));
}

void test_prompt_continue_asks_for_the_next_line_only() {
    announce("prompt: continue is the next line");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.source = QStringLiteral("10 PRINT \"HI\"\n20 ");
    const QString text =
        timewarp::ai::build_prompt(Task::Continue, context, QString{}).messages.at(0).content;
    TW_CHECK(text.contains(QStringLiteral("no code fence")));
    TW_CHECK(text.contains(QStringLiteral("At most three lines")));
    TW_CHECK(text.contains(QStringLiteral("```basic")));
    TW_CHECK_EQ(timewarp::ai::task_key(Task::Continue), QStringLiteral("continue"));
}

void test_prompt_diagnose_carries_the_error() {
    announce("prompt: diagnose sends what the run reported");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.file_name = QStringLiteral("guess.bas");
    context.source = QStringLiteral("10 INPUT \"N\"; N\n20 PRINT N + \"x\"\n");
    context.last_output = QStringLiteral("Errors:\n❌ line 20: expected a number, got \"x\"");
    const QString reported = QStringLiteral("❌ line 20: expected a number, got \"x\"");
    const QString text =
        timewarp::ai::build_prompt(Task::Diagnose, context, reported).messages.at(0).content;
    TW_CHECK(text.contains(QStringLiteral("reported the message below")));
    TW_CHECK(text.contains(reported));
    TW_CHECK(text.contains(QStringLiteral("```basic")));
    TW_CHECK(text.contains(QStringLiteral("20 PRINT N")));
    // The last run's output is evidence, the same as it is for `fix`.
    TW_CHECK(text.contains(QStringLiteral("last run reported")));
    TW_CHECK_EQ(timewarp::ai::task_key(Task::Diagnose), QStringLiteral("diagnose"));
    TW_CHECK_EQ(timewarp::ai::task_label(Task::Diagnose), QStringLiteral("Diagnose"));
}

void test_prompt_write_sends_no_program() {
    announce("prompt: write is not about the open document");
    Context context;
    context.language = QStringLiteral("PILOT");
    context.source = QStringLiteral("T: something else entirely\n");
    const Conversation conversation = timewarp::ai::build_prompt(
        Task::Write, context, QStringLiteral("a quiz about the solar system"));
    const QString text = conversation.messages.at(0).content;
    TW_CHECK(text.contains(QStringLiteral("a quiz about the solar system")));
    TW_CHECK(!text.contains(QStringLiteral("something else entirely")));
}

void test_prompt_truncates_a_huge_program() {
    announce("prompt: a huge program is cut, and says so");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.source = QString(QStringLiteral("10 REM a line\n")).repeated(2000);
    const QString text = timewarp::ai::build_prompt(Task::Explain, context, QString{}).messages
                             .at(0)
                             .content;
    TW_CHECK(text.contains(QStringLiteral("cut here")));
    // The instruction plus the cap plus the fence, comfortably under what a small
    // model accepts.
    TW_CHECK(text.size() < timewarp::ai::max_context_characters() + 4000);
}

void test_translation_target_is_the_users_words() {
    announce("prompt: translate names the target");
    Context context;
    context.language = QStringLiteral("BASIC");
    context.source = QStringLiteral("10 PRINT \"HI\"\n");
    const QString text =
        timewarp::ai::build_prompt(Task::Translate, context, QStringLiteral("Logo"))
            .messages.at(0)
            .content;
    TW_CHECK(text.contains(QStringLiteral("in Logo")));
    TW_CHECK(text.contains(QStringLiteral("```basic")));
}

void test_extract_code() {
    announce("prompt: the code inside an answer");
    TW_CHECK_EQ(timewarp::ai::extract_code(
                    QStringLiteral("Here you go:\n\n```logo\nFD 10\n```\nThat draws.")),
                QStringLiteral("FD 10"));
    // The longest block is the program: a two-line illustration before the file is
    // not what Insert means.
    TW_CHECK_EQ(timewarp::ai::extract_code(QStringLiteral(
                    "```basic\n10 PRINT \"X\"\n```\nand the whole file:\n"
                    "```basic\n10 PRINT \"X\"\n20 GOTO 10\n```")),
                QStringLiteral("10 PRINT \"X\"\n20 GOTO 10"));
    // No fence: the answer itself is the program.
    TW_CHECK_EQ(timewarp::ai::extract_code(QStringLiteral("  FD 10\n")),
                QStringLiteral("FD 10"));
    // An unterminated fence is not a program, and must not lose the text.
    TW_CHECK_EQ(timewarp::ai::extract_code(QStringLiteral("```logo\nFD 10")),
                QStringLiteral("```logo\nFD 10"));
}


}  // namespace

int main(int argc, char** argv) {
    // The settings cases write through QSettings, so the identity and the format
    // are pinned before anything reads them, and the file lives in a scratch
    // directory that dies with the run: a suite must never touch the assistant's
    // real configuration, which holds a key.
    QCoreApplication app{argc, argv};
    QCoreApplication::setOrganizationName(QStringLiteral("TimeWarpAiTests"));
    QCoreApplication::setApplicationName(QStringLiteral("AiTests"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QTemporaryDir settings_dir;
    TW_CHECK(settings_dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings_dir.path());
    // The key's home is pinned to the settings file for the whole suite. On a
    // machine with a real keyring the platform store would otherwise keep secrets
    // between cases -- and a test must never write to the keychain of the person
    // running it.
    qputenv("TRANSWARP_AI_KEYRING", "file");
    TW_CHECK(timewarp::ai::available_keyring() == timewarp::ai::KeyRing::File);

    test_base_url_validation();
    test_endpoint_assembly();
    test_protocol_keys();
    test_presets_name_an_endpoint_not_a_model();
    test_readiness();
    test_a_remote_endpoint_needs_consent();
    test_plain_http_is_refused_remotely();
    test_a_private_network_endpoint_is_allowed_with_consent();
    test_saved_configuration_round_trip();
    test_the_conversation_store();
    test_the_keyring_is_a_seam();
    test_environment_wins();
    test_redaction();
    test_system_prompt_names_the_languages();
    test_prompt_explain_carries_the_program();
    test_prompt_selection_wins_over_the_document();
    test_prompt_fix_carries_the_last_run();
    test_prompt_continue_asks_for_the_next_line_only();
    test_prompt_diagnose_carries_the_error();
    test_prompt_write_sends_no_program();
    test_prompt_truncates_a_huge_program();
    test_translation_target_is_the_users_words();
    test_extract_code();
    return tw::test::summary("ai");
}
