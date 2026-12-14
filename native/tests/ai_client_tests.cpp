// SPDX-License-Identifier: MIT
//
// Adapted from Time Warp Studio 24.0.0 (commit 1da96f1), Copyright (c) 2025
// Honey Badger Universe. See docs/maintainer/studio-35/ULTIMATE-ACCEPTANCE.md.
//
// The AI assistant's transport: what a request looks like, how an answer is read,
// and what happens when the service says no.
//
// The first half gives the client a transport of the test's own, so every branch is
// reachable on a build machine with no internet: a 200 with an OpenAI envelope, a
// 200 with an Anthropic one, a 401 with an error object, a body that is not JSON, a
// body split across two reads, and a cancellation that arrives after the button was
// pressed. The second half points the real client at a server this test runs on
// loopback -- the one thing a fake transport cannot prove: that Qt's own HTTP stack
// reads what an endpoint sends.
//
// What is *not* covered here on purpose: what a real model says. That is not a
// property of this program, and a test that asserted it would be a test of somebody
// else's service.

#include <cstdio>
#include <cstring>

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>

#include "check.hpp"
#include "timewarp/ai/client.hpp"
#include "timewarp/ai/config.hpp"
#include "timewarp/ai/prompt.hpp"

namespace {

using timewarp::ai::Config;
using timewarp::ai::Conversation;
using timewarp::ai::Message;
using timewarp::ai::Protocol;
using timewarp::ai::Reply;

void announce(const char* name) {
    std::printf("-- %s\n", name);
    std::fflush(stdout);
}

/// Runs the event loop until every pending zero-delay timer has fired. The fake
/// transport finishes its reply on one, so one round of the loop is one answer.
void settle() {
    QEventLoop loop;
    QTimer::singleShot(10, &loop, &QEventLoop::quit);
    loop.exec();
}

/// Pumps the event loop until `done` returns true or the deadline passes. The
/// loopback server answers on this same thread, so a test that blocked on the
/// socket would deadlock; this is what lets both run.
template <class Predicate>
bool wait_for(Predicate done, int milliseconds = 4000) {
    QElapsedTimer clock;
    clock.start();
    while (!done()) {
        if (clock.elapsed() > milliseconds) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return true;
}

/// A reply the test decides the outcome of: a status, a body, and optionally a
/// transport error.
class FakeReply final : public QNetworkReply {
public:
    FakeReply(QNetworkAccessManager::Operation operation, const QNetworkRequest& request,
              QObject* parent)
        : QNetworkReply(parent) {
        setOperation(operation);
        setRequest(request);
        setUrl(request.url());
        open(QIODevice::ReadOnly);
    }

    void set_status(int status) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
    }
    void set_body(QByteArray body) { body_ = std::move(body); }
    /// Delivers `bytes` now, the way a streaming transport does before `finish`.
    void pump(const QByteArray& bytes) {
        body_ += bytes;
        emit readyRead();
    }
    void set_failure(int error, const QString& text) {
        setError(static_cast<NetworkError>(error), text);
    }

    void finish() {
        setFinished(true);
        emit finished();
    }

    void abort() override {
        if (isFinished()) {
            return;
        }
        setError(OperationCanceledError, QStringLiteral("cancelled"));
        setFinished(true);
        emit finished();
    }

    [[nodiscard]] qint64 bytesAvailable() const override {
        return static_cast<qint64>(body_.size()) - offset_ + QIODevice::bytesAvailable();
    }

protected:
    qint64 readData(char* data, qint64 maximum) override {
        if (offset_ >= body_.size()) {
            return -1;
        }
        const qint64 remaining = static_cast<qint64>(body_.size()) - offset_;
        const qint64 count = std::min(maximum, remaining);
        std::memcpy(data, body_.constData() + offset_, static_cast<std::size_t>(count));
        offset_ += count;
        return count;
    }

private:
    QByteArray body_;
    qint64 offset_ = 0;
};

/// A transport that answers with whatever the test set, and records what was sent.
class FakeNetwork final : public QNetworkAccessManager {
public:
    QNetworkRequest request;
    QNetworkAccessManager::Operation last_operation =
        QNetworkAccessManager::UnknownOperation;
    QByteArray payload;
    int status = 200;
    QByteArray body;
    int network_error = 0;
    QString network_error_text;
    int posts = 0;
    /// True for the streaming tests, which deliver the body in pieces and finish it
    /// themselves.
    bool auto_finish = true;
    FakeReply* last = nullptr;

    void pump(const QByteArray& bytes) {
        if (last != nullptr) {
            last->pump(bytes);
        }
    }
    void finish() {
        if (last != nullptr) {
            last->finish();
        }
    }

    void respond(QByteArray json, int http_status = 200) {
        body = std::move(json);
        status = http_status;
    }

    /// A transport failure: no HTTP status, because the request never got an
    /// answer. `keep_status` models the other case -- Qt flags an HTTP error (a 401
    /// is `AuthenticationRequiredError`) *and* reports the status.
    void fail(int error, bool keep_status = false) {
        network_error = error;
        if (!keep_status) {
            status = 0;
        }
    }

protected:
    QNetworkReply* createRequest(Operation operation, const QNetworkRequest& incoming,
                                 QIODevice* outgoing) override {
        request = incoming;
        last_operation = operation;
        payload = outgoing != nullptr ? outgoing->readAll() : QByteArray{};
        ++posts;
        auto* reply = new FakeReply{operation, incoming, this};
        last = reply;
        // Qt's own behaviour: a transport failure has no HTTP status at all, while
        // an HTTP error arrives as both a status *and* a network error (a 401 is
        // `AuthenticationRequiredError`). The client must prefer the status, and
        // this fake is faithful about the difference so the suite can hold it to
        // that.
        reply->set_body(body);
        if (network_error != 0) {
            reply->set_failure(network_error, network_error_text);
        }
        if (status > 0) {
            reply->set_status(status);
        }
        if (auto_finish) {
            QTimer::singleShot(0, reply, [reply] { reply->finish(); });
        }
        // Otherwise the pieces are delivered by the test through `pump`/`finish`.
        return reply;
    }
};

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


// -- the exchange ----------------------------------------------------------

void test_openai_body() {
    announce("client: the OpenAI-compatible body");
    Config config = example_config();
    config.max_tokens = 512;
    config.temperature = 0.3;

    Conversation conversation;
    conversation.system = QStringLiteral("be brief");
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hello")});
    conversation.messages.append(
        Message{QStringLiteral("assistant"), QStringLiteral("hi")});
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("again")});

    const QJsonObject root =
        QJsonDocument::fromJson(timewarp::ai::body_for(config, conversation)).object();
    TW_CHECK_EQ(root.value(QStringLiteral("model")).toString(),
                QStringLiteral("deepseek-chat"));
    TW_CHECK_EQ(root.value(QStringLiteral("max_tokens")).toInt(), 512);
    TW_CHECK(root.value(QStringLiteral("temperature")).toDouble() > 0.29);
    // Every request streams, and the usage flag is what keeps the counts arriving.
    TW_CHECK_EQ(root.value(QStringLiteral("stream")).toBool(), true);
    TW_CHECK(root.value(QStringLiteral("stream_options"))
                 .toObject()
                 .value(QStringLiteral("include_usage"))
                 .toBool());
    const QJsonArray turns = root.value(QStringLiteral("messages")).toArray();
    TW_CHECK_EQ(turns.size(), 4);
    TW_CHECK_EQ(turns.at(0).toObject().value(QStringLiteral("role")).toString(),
                QStringLiteral("system"));
    TW_CHECK_EQ(turns.at(1).toObject().value(QStringLiteral("content")).toString(),
                QStringLiteral("hello"));
}

void test_anthropic_body() {
    announce("client: the Anthropic body");
    Config config = example_config();
    config.protocol = Protocol::Anthropic;
    config.base_url = QStringLiteral("https://api.anthropic.com/v1");

    Conversation conversation;
    conversation.system = QStringLiteral("be brief");
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("one")});
    // Two questions in a row is legal here and a 400 to Anthropic: adjacent turns
    // with the same role are joined rather than refused.
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("two")});
    conversation.messages.append(
        Message{QStringLiteral("assistant"), QStringLiteral("answer")});
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("three")});

    const QJsonObject root =
        QJsonDocument::fromJson(timewarp::ai::body_for(config, conversation)).object();
    TW_CHECK_EQ(root.value(QStringLiteral("system")).toString(),
                QStringLiteral("be brief"));
    const QJsonArray turns = root.value(QStringLiteral("messages")).toArray();
    TW_CHECK_EQ(turns.size(), 3);
    TW_CHECK_EQ(turns.at(0).toObject().value(QStringLiteral("role")).toString(),
                QStringLiteral("user"));
    TW_CHECK_EQ(turns.at(0).toObject().value(QStringLiteral("content")).toString(),
                QStringLiteral("one\n\ntwo"));
    TW_CHECK_EQ(turns.at(1).toObject().value(QStringLiteral("role")).toString(),
                QStringLiteral("assistant"));
    // Anthropic streams in its Messages API, where the counts arrive as events.
    TW_CHECK_EQ(root.value(QStringLiteral("stream")).toBool(), true);
}

void test_request_headers() {
    announce("client: the request carries the right auth");
    Config config = example_config();
    config.api_key = QStringLiteral("sk-test");
    QNetworkRequest openai = timewarp::ai::request_for(config);
    TW_CHECK_EQ(openai.url().toString(),
                QStringLiteral("https://api.deepseek.com/v1/chat/completions"));
    TW_CHECK_EQ(openai.rawHeader("Authorization").toStdString(), std::string{"Bearer sk-test"});
    TW_CHECK_EQ(openai.header(QNetworkRequest::ContentTypeHeader).toString(),
                QStringLiteral("application/json"));
    // A redirect is not followed at all, so the key cannot be forwarded to an
    // address the user did not name.
    TW_CHECK(openai.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt() ==
             static_cast<int>(QNetworkRequest::ManualRedirectPolicy));

    Config anthropic = config;
    anthropic.protocol = Protocol::Anthropic;
    anthropic.base_url = QStringLiteral("https://api.anthropic.com/v1");
    const QNetworkRequest request = timewarp::ai::request_for(anthropic);
    TW_CHECK_EQ(request.rawHeader("x-api-key").toStdString(), std::string{"sk-test"});
    TW_CHECK(!request.rawHeader("anthropic-version").isEmpty());
    TW_CHECK(request.rawHeader("Authorization").isEmpty());

    // A local server: no key, no auth header, and no accidental "Bearer " with
    // nothing after it.
    Config local = example_config();
    local.api_key.clear();
    const QNetworkRequest anonymous = timewarp::ai::request_for(local);
    TW_CHECK(anonymous.rawHeader("Authorization").isEmpty());
}

void test_parse_openai_reply() {
    announce("client: reading an OpenAI answer");
    const QByteArray body = R"({"model":"deepseek-chat","choices":[{"message":{"role":"assistant","content":"Draw a square."},"finish_reason":"stop"}],"usage":{"prompt_tokens":12,"completion_tokens":4}})";
    const Reply reply = timewarp::ai::parse_reply(Protocol::OpenAi, 200, body);
    TW_CHECK(reply.ok);
    TW_CHECK_EQ(reply.text, QStringLiteral("Draw a square."));
    TW_CHECK_EQ(reply.model, QStringLiteral("deepseek-chat"));
    TW_CHECK_EQ(reply.prompt_tokens, 12);
    TW_CHECK_EQ(reply.completion_tokens, 4);
    TW_CHECK(reply.error.isEmpty());

    // The array-of-parts form some compatible servers send.
    const Reply parts = timewarp::ai::parse_reply(
        Protocol::OpenAi, 200,
        R"({"choices":[{"message":{"content":[{"type":"text","text":"part one "},{"type":"text","text":"two"}]}}]})");
    TW_CHECK_EQ(parts.text, QStringLiteral("part one two"));
}

void test_parse_anthropic_reply() {
    announce("client: reading an Anthropic answer");
    const QByteArray body = R"({"model":"claude-local","content":[{"type":"text","text":"FD 100"}],"usage":{"input_tokens":9,"output_tokens":3},"stop_reason":"end_turn"})";
    const Reply reply = timewarp::ai::parse_reply(Protocol::Anthropic, 200, body);
    TW_CHECK(reply.ok);
    TW_CHECK_EQ(reply.text, QStringLiteral("FD 100"));
    TW_CHECK_EQ(reply.prompt_tokens, 9);
    TW_CHECK_EQ(reply.completion_tokens, 3);
}

void test_parse_errors() {
    announce("client: reading a refusal");
    const Reply unauthorised = timewarp::ai::parse_reply(
        Protocol::OpenAi, 401,
        R"({"error":{"message":"Incorrect API key provided","type":"invalid_request_error"}})");
    TW_CHECK(!unauthorised.ok);
    TW_CHECK(unauthorised.error.contains(QStringLiteral("key was rejected")));
    TW_CHECK(unauthorised.error.contains(QStringLiteral("Incorrect API key provided")));

    const Reply missing = timewarp::ai::parse_reply(Protocol::Anthropic, 404,
                                                    R"({"type":"error","error":{"type":"not_found_error","message":"model: nope"}})");
    TW_CHECK(!missing.ok);
    TW_CHECK(missing.error.contains(QStringLiteral("base URL")));
    TW_CHECK(missing.error.contains(QStringLiteral("model: nope")));

    const Reply limited = timewarp::ai::parse_reply(Protocol::OpenAi, 429, "Too Many Requests");
    TW_CHECK(!limited.ok);
    TW_CHECK(limited.error.contains(QStringLiteral("rate-limiting")));
    // A body that is not JSON at all is still a sentence, not a crash.
    TW_CHECK(limited.error.contains(QStringLiteral("Too Many Requests")));

    const Reply html = timewarp::ai::parse_reply(Protocol::OpenAi, 502,
                                                 "<html><body>bad gateway</body></html>");
    TW_CHECK(!html.ok);
    TW_CHECK(html.error.contains(QStringLiteral("internal error")));

    // A redirect is not chased, because the key would go with it.
    const Reply moved = timewarp::ai::parse_reply(Protocol::OpenAi, 302, QString{}.toUtf8());
    TW_CHECK(!moved.ok);
    TW_CHECK(moved.error.contains(QStringLiteral("redirected")));

    // A 200 with nothing in it is reported as an error rather than shown as an
    // empty answer.
    const Reply empty = timewarp::ai::parse_reply(Protocol::OpenAi, 200, R"({"choices":[]})");
    TW_CHECK(!empty.ok);
    TW_CHECK(!empty.error.isEmpty());
}

void test_network_error_sentences() {
    announce("client: transport failures in words");
    TW_CHECK(timewarp::ai::describe_network_error(
                 static_cast<int>(QNetworkReply::HostNotFoundError))
                 .contains(QStringLiteral("host")));
    TW_CHECK(timewarp::ai::describe_network_error(
                 static_cast<int>(QNetworkReply::ConnectionRefusedError))
                 .contains(QStringLiteral("refused")));
    TW_CHECK(timewarp::ai::describe_network_error(
                 static_cast<int>(QNetworkReply::TimeoutError))
                 .contains(QStringLiteral("timed out")));
    TW_CHECK(!timewarp::ai::describe_network_error(9999).isEmpty());
}

void test_models_answer_is_read() {
    announce("client: reading a model list");
    const QStringList models = timewarp::ai::parse_models(
        R"({"object":"list","data":[{"id":"llama3.2:latest"},{"id":"deepseek-chat"},{"id":"deepseek-chat"}]})");
    TW_CHECK_EQ(models.size(), 2);
    // Sorted, and never the same name twice: a dropdown of duplicates is a
    // dropdown nobody can use.
    if (models.size() == 2) {
        TW_CHECK_EQ(models.at(0), QStringLiteral("deepseek-chat"));
        TW_CHECK_EQ(models.at(1), QStringLiteral("llama3.2:latest"));
    }
    // A service that does not implement the call, or answers with something else,
    // is an empty list rather than an error: the dialog says "type the name
    // instead".
    TW_CHECK(timewarp::ai::parse_models("not json").isEmpty());
    TW_CHECK(timewarp::ai::parse_models(R"({"models":[]})").isEmpty());

    Config config = example_config();
    config.api_key = QStringLiteral("sk-test");
    const QNetworkRequest request = timewarp::ai::models_request(config);
    TW_CHECK_EQ(request.url().toString(),
                QStringLiteral("https://api.deepseek.com/v1/models"));
    TW_CHECK(!request.rawHeader("Authorization").isEmpty());
}

void test_client_asks_for_the_models() {
    announce("client: a model list, live");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(R"({"data":[{"id":"m-one"},{"id":"m-two"}]})");

    timewarp::ai::Client client{std::move(network)};
    QStringList listed;
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::modelsListed,
                     [&listed](const QStringList& models) { listed = models; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    // No model named: asking what the models are must not require knowing one.
    Config config = example_config();
    config.model.clear();
    client.listModels(config);
    settle();
    TW_CHECK(failure.isEmpty());
    TW_CHECK_EQ(listed.size(), 2);
    TW_CHECK_EQ(listed.value(0), QStringLiteral("m-one"));
    // A GET with no body: the request is a question, not a conversation.
    TW_CHECK(transport->last_operation == QNetworkAccessManager::GetOperation);
    TW_CHECK(transport->payload.isEmpty());
}

void test_a_chat_request_is_a_post() {
    announce("client: a conversation is a post");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(R"({"choices":[{"message":{"content":"hello"}}]})");
    timewarp::ai::Client client{std::move(network)};
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    settle();
    TW_CHECK(transport->last_operation == QNetworkAccessManager::PostOperation);
    TW_CHECK(!transport->payload.isEmpty());
}

// A hosted endpoint used to be asked for the whole answer, because its token
// counts and its one finished string were what the panel reported and neither
// arrived inside a stream. Both protocols now carry the counts as events, so every
// request streams and Stop can end an answer that is half written.
void test_every_endpoint_is_asked_to_stream() {
    announce("client: a hosted endpoint streams too");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(R"({"choices":[{"message":{"content":"ok"}}]})");
    timewarp::ai::Client client{std::move(network)};
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    settle();
    TW_CHECK(transport->payload.contains("\"stream\":true"));
    TW_CHECK(transport->payload.contains("include_usage"));
    TW_CHECK(timewarp::ai::is_local_endpoint(example_config()) == false);
}

// A service that ignores `stream` answers with one JSON document rather than
// events. That body is all the client has, so the ordinary reader gets it.
void test_a_service_that_ignores_stream_is_still_read() {
    announce("client: an answer that is not events");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(R"({"model":"deepseek-chat","choices":[{"message":{"content":"whole"}}],
                          "usage":{"prompt_tokens":3,"completion_tokens":1}})");
    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const timewarp::ai::Reply& reply) { answer = reply.text; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    settle();
    TW_CHECK(failure.isEmpty());
    TW_CHECK_EQ(answer.toStdString(), std::string{"whole"});
}

// The answer arrives in pieces, the user presses Stop, and nothing else is
// delivered: a hosted endpoint's half-written sentence is abandoned like a local
// one's, which is the whole point of asking for a stream.
void test_a_hosted_stream_can_be_stopped() {
    announce("client: stop ends a hosted answer");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->auto_finish = false;
    transport->status = 200;

    timewarp::ai::Client client{std::move(network)};
    QStringList pieces;
    bool answered = false;
    bool failure_reported = false;
    QObject::connect(&client, &timewarp::ai::Client::delta,
                     [&pieces](const QString& text) { pieces.append(text); });
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answered](const timewarp::ai::Reply&) { answered = true; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure_reported](const QString&) { failure_reported = true; });

    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    transport->pump("data: {\"choices\":[{\"delta\":{\"content\":\"Half\"}}]}\n");
    settle();
    TW_CHECK_EQ(pieces.size(), 1);
    TW_CHECK(client.busy());

    client.cancel();
    settle();
    TW_CHECK(!client.busy());
    TW_CHECK(!answered);
    TW_CHECK(!failure_reported);
    TW_CHECK_EQ(pieces.join(QString{}).toStdString(), std::string{"Half"});
}

// A data line split across two transport reads is still one event: the buffer is
// what makes malformed framing a test rather than a field report.
void test_a_split_event_is_still_one_event() {
    announce("client: a split event");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->auto_finish = false;
    transport->status = 200;

    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const timewarp::ai::Reply& reply) { answer = reply.text; });
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    transport->pump("data: {\"choices\":[{\"delta\":{\"cont");
    settle();
    transport->pump("ent\":\"joined\"}}]}\n");
    transport->finish();
    settle();
    TW_CHECK_EQ(answer.toStdString(), std::string{"joined"});
}

void test_a_local_endpoint_streams_in_order() {
    announce("client: a local endpoint streams");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->auto_finish = false;
    transport->status = 200;

    timewarp::ai::Client client{std::move(network)};
    QStringList pieces;
    QString answer;
    QString failure;
    bool answered = false;
    QObject::connect(&client, &timewarp::ai::Client::delta,
                     [&pieces](const QString& text) { pieces.append(text); });
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answered, &answer](const timewarp::ai::Reply& reply) {
                         answered = true;
                         answer = reply.text;
                     });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config local = example_config();
    local.base_url = QStringLiteral("http://127.0.0.1:11434/v1");
    TW_CHECK(timewarp::ai::is_local_endpoint(local));
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(local, conversation);
    TW_CHECK(transport->payload.contains("\"stream\":true"));
    TW_CHECK(transport->payload.contains("include_usage"));

    transport->pump("data: {\"model\":\"local-1\",\"choices\":[{\"delta\":{\"content\":\"Hel\"}}]}\n");
    settle();
    TW_CHECK_EQ(pieces.size(), 1);
    TW_CHECK(!answered);

    transport->pump("data: {\"choices\":[{\"delta\":{\"content\":\"lo\"}}]}\n\n");
    transport->pump("data: [DONE]\n\n");
    // A line without its newline at the end of the stream is still read.
    transport->pump("data: {\"choices\":[],\"usage\":{\"prompt_tokens\":4,\"completion_tokens\":2}}");
    transport->finish();
    settle();

    TW_CHECK(failure.isEmpty());
    TW_CHECK(answered);
    TW_CHECK_EQ(pieces.join(QString{}).toStdString(), std::string{"Hello"});
    TW_CHECK_EQ(answer.toStdString(), std::string{"Hello"});
}

void test_an_anthropic_stream_is_read_the_same_way() {
    announce("client: an Anthropic stream");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->auto_finish = false;

    timewarp::ai::Client client{std::move(network)};
    QStringList pieces;
    QString answer;
    QObject::connect(&client, &timewarp::ai::Client::delta,
                     [&pieces](const QString& text) { pieces.append(text); });
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const timewarp::ai::Reply& reply) { answer = reply.text; });

    Config local = example_config();
    local.protocol = Protocol::Anthropic;
    local.base_url = QStringLiteral("http://localhost:8080");
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(local, conversation);

    transport->pump("event: message_start\ndata: {\"type\":\"message_start\",\"message\":"
                    "{\"model\":\"claude-local\",\"usage\":{\"input_tokens\":7}}}\n\n");
    transport->pump("event: content_block_delta\ndata: {\"type\":\"content_block_delta\","
                    "\"delta\":{\"type\":\"text_delta\",\"text\":\"Hi \"}}\n\n");
    transport->pump("event: content_block_delta\ndata: {\"type\":\"content_block_delta\","
                    "\"delta\":{\"type\":\"text_delta\",\"text\":\"there\"}}\n\n");
    transport->pump("event: message_delta\ndata: {\"type\":\"message_delta\","
                    "\"usage\":{\"output_tokens\":2}}\n\n");
    transport->finish();
    settle();

    TW_CHECK_EQ(pieces.join(QString{}).toStdString(), std::string{"Hi there"});
    TW_CHECK_EQ(answer.toStdString(), std::string{"Hi there"});
}

void test_client_answers() {
    announce("client: a successful exchange");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(
        R"({"model":"deepseek-chat","choices":[{"message":{"content":"try FD 100"}}],"usage":{"prompt_tokens":3,"completion_tokens":2}})");

    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QString failure;
    int starts = 0;
    QObject::connect(&client, &timewarp::ai::Client::started, [&starts] { ++starts; });
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const Reply& reply) { answer = reply.text; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config config = example_config();
    config.api_key = QStringLiteral("sk-test");
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hello")});
    client.send(config, conversation);
    TW_CHECK(client.busy());
    TW_CHECK_EQ(starts, 1);
    settle();
    TW_CHECK(!client.busy());
    TW_CHECK_EQ(answer, QStringLiteral("try FD 100"));
    TW_CHECK(failure.isEmpty());
    // What the transport received is what the client built: one POST, the model in
    // the body, and the key in the header rather than the body.
    TW_CHECK_EQ(transport->posts, 1);
    TW_CHECK_EQ(transport->request.rawHeader("Authorization").toStdString(),
                std::string{"Bearer sk-test"});
    const QJsonObject sent = QJsonDocument::fromJson(transport->payload).object();
    TW_CHECK_EQ(sent.value(QStringLiteral("model")).toString(),
                QStringLiteral("deepseek-chat"));
    TW_CHECK(!transport->payload.contains("sk-test"));
}

void test_client_reports_and_redacts() {
    announce("client: a failure never carries the key");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    // A service that echoes the key back in its complaint -- which is exactly the
    // shape a proxy in the middle produces.
    transport->respond("{\"error\":{\"message\":\"bad key sk-leaky\"}}", 401);
    // ... and Qt calls a 401 an `AuthenticationRequiredError`, which is why the
    // client reads the status before the error: the service's own sentence is the
    // one that says which of the two things the user can change is wrong.
    transport->fail(static_cast<int>(QNetworkReply::AuthenticationRequiredError), true);

    timewarp::ai::Client client{std::move(network)};
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config config = example_config();
    config.api_key = QStringLiteral("sk-leaky");
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    settle();
    TW_CHECK(!failure.isEmpty());
    TW_CHECK(failure.contains(QStringLiteral("***")));
    TW_CHECK(!failure.contains(QStringLiteral("sk-leaky")));
    // The service's message, in the words a person can act on -- not "the network
    // request failed", which is what a status-less reading of the same reply gives.
    TW_CHECK(failure.contains(QStringLiteral("key was rejected")));
    TW_CHECK(failure.contains(QStringLiteral("bad key")));
}

void test_client_transport_error() {
    announce("client: a refused connection is a sentence");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->fail(static_cast<int>(QNetworkReply::ConnectionRefusedError));

    timewarp::ai::Client client{std::move(network)};
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    settle();
    TW_CHECK(failure.contains(QStringLiteral("refused")));
    TW_CHECK(!client.busy());
}

void test_client_refuses_an_unusable_configuration() {
    announce("client: no model, no request");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    timewarp::ai::Client client{std::move(network)};
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config config = example_config();
    config.enabled = false;
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    TW_CHECK(failure.contains(QStringLiteral("switched off")));
    // Nothing was sent: the refusal happens before any bytes leave.
    TW_CHECK_EQ(transport->posts, 0);
}

void test_client_refuses_without_consent() {
    announce("client: consent before a remote request");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    timewarp::ai::Client client{std::move(network)};
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config config = example_config();
    config.consented = false;
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    TW_CHECK(failure.contains(QStringLiteral("approved")));
    TW_CHECK_EQ(transport->posts, 0);
}

void test_client_cancel_drops_the_answer() {
    announce("client: stop means stop");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(
        R"({"choices":[{"message":{"content":"too late"}}]})");

    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const Reply& reply) { answer = reply.text; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    client.cancel();
    settle();
    // The reply that arrives after the stop is dropped rather than reported as an
    // error: the user asked for silence, and a red "cancelled" afterwards is the
    // program arguing with them.
    TW_CHECK(answer.isEmpty());
    TW_CHECK(failure.isEmpty());
    TW_CHECK(!client.busy());
}

void test_client_sends_one_at_a_time() {
    announce("client: a second send supersedes the first");
    auto network = std::make_unique<FakeNetwork>();
    FakeNetwork* transport = network.get();
    transport->respond(R"({"choices":[{"message":{"content":"second"}}]})");

    timewarp::ai::Client client{std::move(network)};
    QStringList answers;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answers](const Reply& reply) { answers << reply.text; });
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(example_config(), conversation);
    client.send(example_config(), conversation);
    settle();
    TW_CHECK_EQ(answers.size(), 1);
    TW_CHECK_EQ(answers.value(0), QStringLiteral("second"));
    TW_CHECK_EQ(transport->posts, 2);
}

// -- a server on loopback --------------------------------------------------
//
// A fake transport proves the client built the right bytes; it cannot prove that
// Qt's own HTTP stack reads what a real server sends. These cases answer the second
// question, on 127.0.0.1, with no route off the machine.

class LoopbackServer final : public QObject {
public:
    LoopbackServer() {
        connect(&server_, &QTcpServer::newConnection, this, &LoopbackServer::accept);
        listening_ = server_.listen(QHostAddress::LocalHost, 0);
    }

    [[nodiscard]] bool listening() const { return listening_; }
    [[nodiscard]] quint16 port() const { return server_.serverPort(); }
    [[nodiscard]] int connections() const { return connections_; }
    [[nodiscard]] const QByteArray& request() const { return request_; }

    void set_body(QByteArray body, int status = 200) {
        body_ = std::move(body);
        status_ = status;
    }
    /// Answers when the request is complete, but never closes it: the client's own
    /// timeout is what a Timeout case measures.
    void set_silent(bool silent) { silent_ = silent; }

private:
    void accept() {
        QTcpSocket* socket = server_.nextPendingConnection();
        if (socket == nullptr) {
            return;
        }
        ++connections_;
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }

    void read(QTcpSocket* socket) {
        const QByteArray more = socket->readAll();
        request_ += more;
        const int header_end = request_.indexOf("\r\n\r\n");
        if (header_end < 0 || answered_) {
            return;
        }
        int content_length = 0;
        const QByteArray head = request_.left(header_end).toLower();
        const int at = head.indexOf("content-length:");
        if (at >= 0) {
            content_length = head.mid(at + 15).trimmed().split('\r').value(0).toInt();
        }
        if (request_.size() < header_end + 4 + content_length) {
            return;
        }
        answered_ = true;
        if (silent_) {
            return;
        }
        QByteArray response = "HTTP/1.1 " + QByteArray::number(status_) + " OK\r\n";
        response += "Content-Type: application/json\r\n";
        response += "Content-Length: " + QByteArray::number(body_.size()) + "\r\n";
        response += "Connection: close\r\n\r\n";
        response += body_;
        socket->write(response);
        socket->flush();
        socket->disconnectFromHost();
    }

    QTcpServer server_;
    bool listening_ = false;
    bool silent_ = false;
    bool answered_ = false;
    int status_ = 200;
    int connections_ = 0;
    QByteArray body_;
    QByteArray request_;
};

[[nodiscard]] Config loopback_config(const LoopbackServer& server, Protocol protocol) {
    Config config;
    config.enabled = true;
    config.consented = true;
    config.protocol = protocol;
    config.base_url = QStringLiteral("http://127.0.0.1:%1/v1").arg(server.port());
    config.model = QStringLiteral("mock-model");
    config.timeout_seconds = 5;
    return config;
}

void test_a_real_openai_endpoint_is_read() {
    announce("loopback: the OpenAI shape over real HTTP");
    LoopbackServer server;
    TW_CHECK(server.listening());
    server.set_body(R"({"model":"mock-model","choices":[{"message":{"content":"from a server"}}],"usage":{"prompt_tokens":5,"completion_tokens":2}})");
    auto network = std::make_unique<QNetworkAccessManager>();
    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const Reply& reply) { answer = reply.text; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(loopback_config(server, Protocol::OpenAi), conversation);
    TW_CHECK(wait_for([&] { return !answer.isEmpty() || !failure.isEmpty(); }));
    TW_CHECK(failure.isEmpty());
    TW_CHECK_EQ(answer, QStringLiteral("from a server"));
    TW_CHECK(server.connections() >= 1);
    TW_CHECK(server.request().startsWith("POST /v1/chat/completions"));
}

void test_a_real_anthropic_endpoint_is_read() {
    announce("loopback: the Anthropic shape over real HTTP");
    LoopbackServer server;
    TW_CHECK(server.listening());
    server.set_body(R"({"model":"mock-model","content":[{"type":"text","text":"from anthropic"}],"usage":{"input_tokens":4,"output_tokens":2}})");
    auto network = std::make_unique<QNetworkAccessManager>();
    timewarp::ai::Client client{std::move(network)};
    QString answer;
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::answered,
                     [&answer](const Reply& reply) { answer = reply.text; });
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });

    Config config = loopback_config(server, Protocol::Anthropic);
    config.api_key = QStringLiteral("sk-loopback");
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    TW_CHECK(wait_for([&] { return !answer.isEmpty() || !failure.isEmpty(); }));
    TW_CHECK(failure.isEmpty());
    TW_CHECK_EQ(answer, QStringLiteral("from anthropic"));
    TW_CHECK(server.request().startsWith("POST /v1/messages"));
    TW_CHECK(server.request().contains("sk-loopback"));
    TW_CHECK(server.request().contains("anthropic-version"));
}

void test_disabled_sends_no_request() {
    announce("loopback: switched off means no connection");
    LoopbackServer server;
    TW_CHECK(server.listening());
    auto network = std::make_unique<QNetworkAccessManager>();
    timewarp::ai::Client client{std::move(network)};
    Config config = loopback_config(server, Protocol::OpenAi);
    config.enabled = false;
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    // Give a request time to appear if one were ever built.
    settle();
    settle();
    TW_CHECK_EQ(server.connections(), 0);
}

void test_a_real_timeout_is_a_sentence() {
    announce("loopback: a silent server times out");
    LoopbackServer server;
    TW_CHECK(server.listening());
    server.set_silent(true);
    auto network = std::make_unique<QNetworkAccessManager>();
    timewarp::ai::Client client{std::move(network)};
    QString failure;
    QObject::connect(&client, &timewarp::ai::Client::failed,
                     [&failure](const QString& message) { failure = message; });
    Config config = loopback_config(server, Protocol::OpenAi);
    Conversation conversation;
    conversation.messages.append(Message{QStringLiteral("user"), QStringLiteral("hi")});
    client.send(config, conversation);
    // Five seconds is the configuration's floor; the test waits a little past it.
    TW_CHECK(wait_for([&] { return !failure.isEmpty(); }, 8000));
    TW_CHECK(failure.contains(QStringLiteral("timed out")));
}


}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    QCoreApplication::setOrganizationName(QStringLiteral("TimeWarpAiClientTests"));
    QCoreApplication::setApplicationName(QStringLiteral("AiClientTests"));

    test_openai_body();
    test_anthropic_body();
    test_request_headers();
    test_parse_openai_reply();
    test_parse_anthropic_reply();
    test_parse_errors();
    test_network_error_sentences();
    test_models_answer_is_read();
    test_client_asks_for_the_models();
    test_a_chat_request_is_a_post();
    test_every_endpoint_is_asked_to_stream();
    test_a_service_that_ignores_stream_is_still_read();
    test_a_hosted_stream_can_be_stopped();
    test_a_split_event_is_still_one_event();
    test_a_local_endpoint_streams_in_order();
    test_an_anthropic_stream_is_read_the_same_way();
    test_client_answers();
    test_client_reports_and_redacts();
    test_client_transport_error();
    test_client_refuses_an_unusable_configuration();
    test_client_refuses_without_consent();
    test_client_cancel_drops_the_answer();
    test_client_sends_one_at_a_time();
    test_a_real_openai_endpoint_is_read();
    test_a_real_anthropic_endpoint_is_read();
    test_disabled_sends_no_request();
    test_a_real_timeout_is_a_sentence();
    return tw::test::summary("ai_client");
}
