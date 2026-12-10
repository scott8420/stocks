#pragma once
// QuoteService -- the network half of the quote seam. One async GET per
// symbol + range (libsoup 3 on the GLib main loop: no threads, no locks), the
// bytes handed to model::parse_chart(). In demo mode the bytes come from
// model::demo_chart_json() instead, after a short beat, through the same
// parser -- the UI cannot tell the difference, which is the point.
//
// Lifetime: the service owns a GCancellable; its destructor cancels every
// request in flight, and a cancelled request never calls back. So a callback
// may touch the Shell that owns the service without a liveness check.
#include "model/Quote.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

typedef struct _SoupSession SoupSession;
typedef struct _GCancellable GCancellable;

namespace stocks {

class QuoteService {
public:
    // `err` is empty on success, a short human reason otherwise.
    using Done = std::function<void(std::optional<model::Series>, const std::string& err)>;

    explicit QuoteService(bool demo);
    ~QuoteService();
    QuoteService(const QuoteService&) = delete;
    QuoteService& operator=(const QuoteService&) = delete;

    void fetch(const std::string& symbol, model::Range r, Done done);
    bool demo() const { return m_demo; }

    struct Request;   // one GET in flight (QuoteService.cpp)
    // Internal: put a request on the wire (fetch() and the one retry use it).
    void send(Request* rq);

private:
    bool                  m_demo = false;
    SoupSession*          m_session = nullptr;
    GCancellable*         m_cancel = nullptr;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);   // demo timers check it
};

}  // namespace stocks
