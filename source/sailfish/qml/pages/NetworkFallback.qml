import QtQuick 2.6

Item {
    id: search
    visible: false
    property QtObject planner
    property bool pending: false
    property int token: 0
    function begin(endpoints) {
        if (!planner || !planner.networkFallback || pending) return
        var raw = planner.networkData(endpoints)
        if (!raw) {
            planner.setNetworkResults([], "Offline timetable unavailable. Use downloaded maps for an estimate.")
            return
        }
        pending = true
        token++
        worker.sendMessage({token: token, pack: raw, args: JSON.stringify({endpoints: endpoints, prefs: planner.preferences})})
    }
    function invalidate() { pending = false; token++ }
    Connections {
        target: search.planner
        onChanged: if (!search.planner.networkFallback && search.pending) search.invalidate()
    }
    WorkerScript {
        id: worker
        source: "NetworkRouting.js"
        onMessage: {
            if (!search.pending || messageObject.token !== search.token || !search.planner.networkFallback) return
            search.pending = false
            var routes = []
            try { routes = JSON.parse(messageObject.routes) } catch (e) { search.planner.setNetworkResults([], "Invalid offline routing result."); return }
            search.planner.setNetworkResults(routes, messageObject.error)
        }
    }
}
