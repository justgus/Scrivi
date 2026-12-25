#pragma once

#include <QApplication>
#include <QFileInfo>
#include <QList>
#include <QPointer>
#include <QVariantMap>

#include <functional>
#include <utility>

#include "AsyncCall.hpp"

// HistoryGate — ⛔ every whole-history read of the Trunk and the Spyglass goes through here, ONE AT A TIME (SP-307 Q4, SP-308 Q5): two at
// once make the second hold the history registry while it waits, and opening a project needs it. No time limit: a first read takes seconds.
// `first`: a Spyglass's page, before the searches still waiting. `done` runs on the UI thread, unless `context` has gone. UI thread only.
namespace HistoryGate {

struct Call {
    QPointer<QObject>                       context;
    std::function<QVariantMap()>            work;
    std::function<void(const QVariantMap&)> done;
};
struct State {
    QList<Call> first, rest;
    bool        busy = false;
};
inline State& state()
{
    static State s;
    return s;
}

inline void next()
{
    State& s = state();
    while (!s.busy && !(s.first.isEmpty() && s.rest.isEmpty())) {
        const Call c = s.first.isEmpty() ? s.rest.takeFirst() : s.first.takeFirst();
        if (c.context.isNull()) { continue; }
        s.busy = true;
        AsyncCall::run<QVariantMap>(qApp, c.work, [c](const QVariantMap& r) {   // the application's: freed even if the asker has gone
            state().busy = false;
            if (!c.context.isNull()) { c.done(r); }
            next();
        }, {}, 0);
    }
}

inline void ask(QObject* context, bool first, std::function<QVariantMap()> work, std::function<void(const QVariantMap&)> done)
{
    (first ? state().first : state().rest).append({context, std::move(work), std::move(done)});
    next();
}

// ⛔ Before every whole-history call, on the worker (the Mac's `withProjectPath`): for a path that is gone the core answers as for an
// empty work and makes a folder THERE for its index, in the way of the work's return [I-0443]. Empty when the work can be read.
inline QVariantMap missing(const QString& path)
{
    if (!path.isEmpty() && QFileInfo::exists(path)) { return {}; }
    return {{QStringLiteral("errorMessage"), QObject::tr("Inkwyn cannot find it")}};
}

} // namespace HistoryGate
