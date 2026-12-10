#include "QuoteService.hpp"
#include "Log.hpp"
#include "model/Demo.hpp"

#include <glibmm/main.h>
#include <libsoup/soup.h>

#include <ctime>

namespace stocks {

struct QuoteService::Request {
    QuoteService*   svc;
    std::string     symbol;
    model::Range    range;
    Done            done;
    SoupMessage*    msg = nullptr;
    bool            second_host = false;   // query1 failed; this is query2
};

namespace {

void on_sent(GObject* src, GAsyncResult* res, gpointer data) {
    auto* rq = static_cast<QuoteService::Request*>(data);
    GError* e = nullptr;
    GBytes* body = soup_session_send_and_read_finish(SOUP_SESSION(src), res, &e);
    if (e && g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
        // The service is going away: no callback, it may be half destroyed.
        g_error_free(e);
        if (rq->msg) g_object_unref(rq->msg);
        delete rq;
        return;
    }
    const guint status = rq->msg ? soup_message_get_status(rq->msg) : 0;
    std::string err;
    std::optional<model::Series> s;
    if (e) {
        err = e->message;
        g_error_free(e);
    } else {
        gsize n = 0;
        const char* p = static_cast<const char*>(g_bytes_get_data(body, &n));
        s = model::parse_chart(std::string_view(p ? p : "", n), &err);
        if (!s && status != 200 && (err.empty() || err == "not JSON")) err = "HTTP " + std::to_string(status);
        if (!s && status == 429) err = "Yahoo is rate limiting; try again in a minute";
    }
    if (body) g_bytes_unref(body);
    if (rq->msg) { g_object_unref(rq->msg); rq->msg = nullptr; }

    // One retry on the second host for a transport failure or a 5xx / 429.
    const bool retryable = !s && (status == 0 || status >= 500 || status == 429);
    if (retryable && !rq->second_host) {
        if (auto lg = log::get(log::Area::Net))
            lg->info("{}: {} -- retrying on query2", rq->symbol, err);
        rq->second_host = true;
        rq->svc->send(rq);
        return;
    }
    if (auto lg = log::get(log::Area::Net)) {
        if (s) lg->debug("{} {}: {} points", rq->symbol, model::spec(rq->range).label, s->c.size());
        else   lg->warn("{} {}: {}", rq->symbol, model::spec(rq->range).label, err);
    }
    rq->done(std::move(s), err);
    delete rq;
}

}  // namespace

QuoteService::QuoteService(bool demo) : m_demo(demo) {
    m_cancel = g_cancellable_new();
    if (!m_demo) {
        m_session = soup_session_new_with_options(
            "user-agent", "Mozilla/5.0 (X11; Linux x86_64) Stocks/0.1 (GNOME)",
            "timeout", 20u, nullptr);
    }
}

QuoteService::~QuoteService() {
    *m_alive = false;
    g_cancellable_cancel(m_cancel);
    if (m_session) {
        soup_session_abort(m_session);
        g_object_unref(m_session);
    }
    g_object_unref(m_cancel);
}

void QuoteService::fetch(const std::string& symbol, model::Range r, Done done) {
    if (m_demo) {
        auto alive = m_alive;
        Glib::signal_timeout().connect_once(
            [alive, symbol, r, done = std::move(done)]() {
                if (!*alive) return;
                const long long now = static_cast<long long>(std::time(nullptr)) / 300 * 300;
                std::string err;
                auto s = model::parse_chart(model::demo_chart_json(symbol, r, now), &err);
                done(std::move(s), err);
            },
            120);
        return;
    }
    send(new Request{this, symbol, r, std::move(done)});
}

void QuoteService::send(Request* rq) {
    const std::string url = model::chart_url(
        rq->symbol, rq->range, rq->second_host ? "query2.finance.yahoo.com" : "query1.finance.yahoo.com");
    rq->msg = soup_message_new("GET", url.c_str());
    if (!rq->msg) {
        rq->done(std::nullopt, "bad URL");
        delete rq;
        return;
    }
    soup_message_headers_append(soup_message_get_request_headers(rq->msg), "Accept", "application/json");
    soup_session_send_and_read_async(m_session, rq->msg, G_PRIORITY_DEFAULT, m_cancel, on_sent, rq);
}

}  // namespace stocks
