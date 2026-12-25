
#include "world/level/tile/wire_handler.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"

#include <vector>

namespace {

enum { WEST = 0, NORTH = 1, EAST = 2, SOUTH = 3, DOWN = 4, UP = 5 };
const int DX[6] = { -1, 0, 1, 0, 0, 0 };
const int DY[6] = {  0, 0, 0, 0, -1, 1 };
const int DZ[6] = {  0, -1, 0, 1, 0, 0 };
inline int iOpposite(int i) { return i ^ (2 >> (i >> 2)); }

const signed char FLOW_IN_TO_FLOW_OUT[16] = {
    -1, WEST, NORTH, NORTH, EAST, -1, EAST, NORTH,
    SOUTH, WEST, -1, WEST, SOUTH, SOUTH, EAST, -1,
};

const unsigned char DIRECT[4][6] = {
    { WEST,  EAST,  NORTH, SOUTH, DOWN, UP },
    { NORTH, SOUTH, EAST,  WEST,  DOWN, UP },
    { EAST,  WEST,  SOUTH, NORTH, DOWN, UP },
    { SOUTH, NORTH, WEST,  EAST,  DOWN, UP },
};
const unsigned char CARDINAL[4][4] = {
    { WEST,  EAST,  NORTH, SOUTH },
    { NORTH, SOUTH, EAST,  WEST  },
    { EAST,  WEST,  SOUTH, NORTH },
    { SOUTH, NORTH, WEST,  EAST  },
};

const int POWER_MIN = 0, POWER_MAX = 15, POWER_STEP = 1;
inline int clampPower(int p) { return p < POWER_MIN ? POWER_MIN : (p > POWER_MAX ? POWER_MAX : p); }

struct Node;

struct Conn { Node* wire; unsigned char dir; bool offer, accept; };

struct WireData {
    int currentPower, virtualPower, externalPower;
    int flowIn, iFlowDir;
    bool added, removed, shouldBreak, root, discovered, searched;

    Conn conns[8];
    int total;
    bool connsSet;
    int connFlowDir;
    signed char heads[4];
};

struct Node {
    int x, y, z;
    unsigned char id;
    bool invalid, conductor, source;
    WireData* wd;
    Node* nb[6];
    Node* hashNext;
    Node* qPrev; Node* qNext;
    int priority;
    Node* neighborWire;
    Node* searchNext;
    bool isWire() const { return wd != 0; }
};

inline bool solidBlocking(unsigned char id) {
    Tile* t = Tile::tiles[id];
    return id && t->material->isSolidBlocking() && t->cube && !t->isSignalSource();
}

template <typename T, int BLOCK>
struct Pool {
    std::vector<T*> blocks;
    int count = 0;
    T* next() {
        if (count == (int)blocks.size() * BLOCK) blocks.push_back(new T[BLOCK]);
        T* t = &blocks[count / BLOCK][count % BLOCK];
        count++;
        return t;
    }
    T* at(int i) { return &blocks[i / BLOCK][i % BLOCK]; }
};

struct PriorityQueue {
    Node* tails[POWER_MAX + 1] = {};
    Node* head = 0;
    Node* tail = 0;

    bool empty() const { return head == 0; }
    bool contains(Node* n) const { return n == head || n->qPrev != 0; }

    void offer(Node* n, int priority) {
        if (contains(n)) {
            if (n->priority == priority) return;
            remove(n);
        }
        insert(n, priority);
    }
    Node* poll() {
        Node* n = head;
        if (!n) return 0;
        Node* next = n->qNext;
        if (!next) {
            clear();
        } else {
            if (n->priority != next->priority) tails[n->priority] = 0;
            n->qNext = 0;
            next->qPrev = 0;
            head = next;
        }
        return n;
    }
    void clear() {
        for (Node* n = head; n; ) { Node* m = n; n = n->qNext; m->qPrev = m->qNext = 0; }
        for (int i = 0; i <= POWER_MAX; i++) tails[i] = 0;
        head = tail = 0;
    }
    void remove(Node* n) {
        Node* prev = n->qPrev;
        Node* next = n->qNext;
        if (n == tail || n->priority != next->priority) {
            if (n == head || n->priority != prev->priority) tails[n->priority] = 0;
            else tails[n->priority] = prev;
        }
        if (n == head) head = next; else prev->qNext = next;
        if (n == tail) tail = prev; else next->qPrev = prev;
        n->qPrev = n->qNext = 0;
    }
    void insert(Node* n, int priority) {
        n->priority = priority;
        if (!head) {
            head = tail = n;
        } else if (priority > head->priority) {
            n->qNext = head; head->qPrev = n; head = n;
        } else if (priority <= tail->priority) {
            tail->qNext = n; n->qPrev = tail; tail = n;
        } else {

            Node* prev = 0;
            for (int i = priority; i <= POWER_MAX && !prev; i++) prev = tails[i];
            Node* next = prev->qNext;
            prev->qNext = n; n->qPrev = prev; n->qNext = next; next->qPrev = n;
        }
        tails[priority] = n;
    }
};

struct SimpleQueue {
    Node* head = 0;
    Node* tail = 0;
    bool empty() const { return head == 0; }
    void offer(Node* n) {
        n->searchNext = 0;
        if (!tail) head = tail = n; else { tail->searchNext = n; tail = n; }
    }
    Node* poll() {
        Node* n = head;
        if (!n) return 0;
        head = n->searchNext;
        if (!head) tail = 0;
        n->searchNext = 0;
        return n;
    }
};

const int HASH_BITS = 12, HASH_SIZE = 1 << HASH_BITS;

struct Handler {
    World* w = 0;
    Pool<Node, 256> nodes;
    Pool<WireData, 64> wires;
    Node* buckets[HASH_SIZE];
    unsigned int bucketGen[HASH_SIZE] = {};
    unsigned int gen = 1;
    SimpleQueue search;
    PriorityQueue updates;
    bool updating = false;

    struct Deferred { unsigned char kind; int x, y, z; };
    std::vector<Deferred> deferred;
    bool draining = false;

    static unsigned int hash(int x, int y, int z) {
        unsigned int h = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u ^ (unsigned int)z * 83492791u;
        return (h ^ (h >> 15)) & (HASH_SIZE - 1);
    }
    Node** bucket(int x, int y, int z) {
        unsigned int b = hash(x, y, z);
        if (bucketGen[b] != gen) { bucketGen[b] = gen; buckets[b] = 0; }
        return &buckets[b];
    }
    void clearNodes() {
        gen++;
        if (gen == 0) {
            for (int i = 0; i < HASH_SIZE; i++) bucketGen[i] = 0;
            gen = 1;
        }
        nodes.count = 0;
        wires.count = 0;
    }

    Node* newNode(int x, int y, int z, unsigned char id, bool asWire) {
        Node* n = nodes.next();
        n->x = x; n->y = y; n->z = z; n->id = id;
        n->invalid = false;
        for (int i = 0; i < 6; i++) n->nb[i] = 0;
        n->hashNext = 0;
        n->qPrev = n->qNext = 0;
        n->neighborWire = 0;
        n->searchNext = 0;
        if (asWire) {
            WireData* d = wires.next();
            d->currentPower = d->virtualPower = worldData(w, x, y, z);
            d->externalPower = 0;
            d->flowIn = 0;
            d->iFlowDir = 0;
            d->added = d->removed = d->shouldBreak = d->root = d->discovered = d->searched = false;
            d->total = 0;
            d->connsSet = false;
            d->connFlowDir = -1;
            d->heads[0] = d->heads[1] = d->heads[2] = d->heads[3] = -1;
            n->wd = d;
            n->conductor = n->source = false;
            n->priority = clampPower(d->virtualPower);
        } else {
            n->wd = 0;
            setFlags(n);
            n->priority = 0;
        }
        return n;
    }
    static void setFlags(Node* n) {
        n->conductor = solidBlocking(n->id);
        n->source = n->id && Tile::tiles[n->id]->isSignalSource();
    }
    Node* newNode(int x, int y, int z) {
        unsigned char id = worldBlock(w, x, y, z);
        return newNode(x, y, z, id, id == BLOCK_REDSTONE_WIRE);
    }

    Node* revalidateNode(Node* n) {
        if (!n->invalid) return n;
        unsigned char id = worldBlock(w, n->x, n->y, n->z);
        bool isWire = id == BLOCK_REDSTONE_WIRE;
        if (n->isWire() != isWire) return newNode(n->x, n->y, n->z, id, isWire);
        n->invalid = false;
        if (isWire) {
            n->wd->root = n->wd->discovered = n->wd->searched = false;
        } else {
            n->id = id;
            setFlags(n);
        }
        return n;
    }

    Node* getOrAddNode(int x, int y, int z) {
        Node** link = bucket(x, y, z);
        for (Node* n = *link; n; link = &n->hashNext, n = n->hashNext) {
            if (n->x != x || n->y != y || n->z != z) continue;
            if (!n->invalid) return n;
            Node* r = revalidateNode(n);
            if (r != n) { r->hashNext = n->hashNext; *link = r; }
            return r;
        }
        Node* n = newNode(x, y, z);
        n->hashNext = *link;
        *link = n;
        return n;
    }
    Node* removeNode(int x, int y, int z) {
        for (Node** link = bucket(x, y, z); *link; link = &(*link)->hashNext) {
            Node* n = *link;
            if (n->x == x && n->y == y && n->z == z) { *link = n->hashNext; n->hashNext = 0; return n; }
        }
        return 0;
    }

    Node* getNeighbor(Node* n, int iDir) {
        Node* nb = n->nb[iDir];
        if (!nb || nb->invalid) {
            Node* old = nb;
            nb = getOrAddNode(n->x + DX[iDir], n->y + DY[iDir], n->z + DZ[iDir]);
            if (nb != old) {
                n->nb[iDir] = nb;
                nb->nb[iOpposite(iDir)] = n;
            }
        }
        return nb;
    }

    static void addConn(WireData* d, Node* wire, int iDir, bool offer, bool accept, int* flowTotal) {
        int i = d->total++;
        d->conns[i].wire = wire; d->conns[i].dir = (unsigned char)iDir;
        d->conns[i].offer = offer; d->conns[i].accept = accept;
        if (d->heads[iDir] < 0) { d->heads[iDir] = (signed char)i; *flowTotal |= 1 << iDir; }
    }
    void setConnections(Node* wire) {
        WireData* d = wire->wd;
        d->total = 0;
        d->connsSet = true;
        d->connFlowDir = -1;
        d->heads[0] = d->heads[1] = d->heads[2] = d->heads[3] = -1;
        int flowTotal = 0;
        bool belowIsConductor = getNeighbor(wire, DOWN)->conductor;
        bool aboveIsConductor = getNeighbor(wire, UP)->conductor;
        for (int iDir = 0; iDir < 4; iDir++) {
            Node* nb = getNeighbor(wire, iDir);
            if (nb->isWire()) {
                addConn(d, nb, iDir, true, true, &flowTotal);
            } else {
                bool sideIsConductor = nb->conductor;
                if (!sideIsConductor) {
                    Node* n = getNeighbor(nb, DOWN);
                    if (n->isWire()) addConn(d, n, iDir, belowIsConductor, true, &flowTotal);
                }
                if (!aboveIsConductor) {
                    Node* n = getNeighbor(nb, UP);
                    if (n->isWire()) addConn(d, n, iDir, true, sideIsConductor, &flowTotal);
                }
            }
        }
        if (d->total > 0) d->connFlowDir = FLOW_IN_TO_FLOW_OUT[flowTotal];
    }

    void invalidate() {
        if (updating)
            for (int i = 0; i < nodes.count; i++) nodes.at(i)->invalid = true;
    }

    static bool needsUpdate(const WireData* d) {
        return d->removed || d->shouldBreak || d->virtualPower != d->currentPower;
    }

    static bool offerPower(WireData* d, int power, int iDir) {
        if (d->removed || d->shouldBreak) return false;
        if (power == d->virtualPower) { d->flowIn |= 1 << iDir; return false; }
        if (power > d->virtualPower) { d->virtualPower = power; d->flowIn = 1 << iDir; return true; }
        return false;
    }

    void discover(Node* wire) {
        WireData* d = wire->wd;
        if (d->discovered) return;
        d->discovered = true;
        d->searched = false;
        if (!d->removed && !d->shouldBreak &&
            !Tile::tiles[BLOCK_REDSTONE_WIRE]->canSurvive(w, wire->x, wire->y, wire->z))
            d->shouldBreak = true;
        d->virtualPower = d->currentPower;
        d->externalPower = POWER_MIN - 1;
        setConnections(wire);
    }

    void findPower(Node* wire, bool ignoreSearched) {
        WireData* d = wire->wd;
        d->virtualPower = d->externalPower;
        d->flowIn = 0;
        if (d->removed || d->shouldBreak) return;
        if (d->externalPower < POWER_MAX - POWER_STEP) {
            for (int i = 0; i < d->total; i++) {
                const Conn& c = d->conns[i];
                if (!c.accept) continue;
                WireData* nd = c.wire->wd;
                if (!ignoreSearched || !nd->searched) {
                    int power = nd->virtualPower - POWER_STEP;
                    offerPower(d, power < POWER_MIN ? POWER_MIN : power, iOpposite(c.dir));
                }
            }
        }
    }

    void findExternalPower(Node* wire) {
        WireData* d = wire->wd;
        if (d->removed || d->shouldBreak || d->externalPower >= POWER_MIN) return;
        d->externalPower = wireExternalPower(w, wire->x, wire->y, wire->z);
        if (d->externalPower > d->virtualPower) d->virtualPower = d->externalPower;
    }

    void search_(Node* wire, bool root, int iBackupFlowDir) {
        search.offer(wire);
        wire->wd->root = root;
        wire->wd->searched = true;
        wire->wd->iFlowDir = iBackupFlowDir;
    }
    void searchRoot(Node* wire, int iBackupFlowDir) {
        if (wire->wd->connFlowDir >= 0) iBackupFlowDir = wire->wd->connFlowDir;
        else if (iBackupFlowDir < 0) iBackupFlowDir = 0;
        search_(wire, true, iBackupFlowDir);
    }

    void findRoot(Node* wire, int iDiscoveryDir) {
        if (wire->wd->discovered) return;
        discover(wire);
        findExternalPower(wire);
        findPower(wire, false);
        if (needsUpdate(wire->wd)) searchRoot(wire, iDiscoveryDir);
    }
    void findRootsAround(Node* wire, int iDir) {
        Node* n = getNeighbor(wire, iDir);
        if (!n->conductor && !n->source) return;
        for (int k = 0; k < 4; k++) {
            int iSide = CARDINAL[wire->wd->iFlowDir][k];
            Node* nb = getNeighbor(n, iSide);
            if (nb->isWire()) findRoot(nb, iSide);
        }
    }
    void findRoots(Node* wire) {
        findRoot(wire, -1);
        if (!wire->wd->searched) return;
        for (int k = 0; k < 6; k++) findRootsAround(wire, DIRECT[wire->wd->iFlowDir][k]);
    }

    void searchNetwork() {
        for (Node* wire = search.head; wire; wire = wire->searchNext) {
            WireData* d = wire->wd;
            for (int k = 0; k < 4; k++) {
                int iDir = CARDINAL[d->iFlowDir][k];
                for (int i = d->heads[iDir]; i >= 0 && i < d->total && d->conns[i].dir == iDir; i++) {
                    const Conn& c = d->conns[i];
                    if (!c.offer) continue;
                    Node* nb = c.wire;
                    WireData* nd = nb->wd;
                    if (nd->searched) continue;
                    discover(nb);
                    findPower(nb, false);
                    if (nd->virtualPower < nd->currentPower) findExternalPower(nb);
                    if (needsUpdate(nd)) search_(nb, false, c.dir);
                }
            }
        }
    }

    void depowerNetwork() {
        while (!search.empty()) {
            Node* wire = search.poll();
            WireData* d = wire->wd;
            findPower(wire, true);
            if (d->root || d->removed || d->shouldBreak || d->virtualPower > POWER_MIN) queueWire(wire);
            else d->virtualPower--;
        }
    }

    void ensureConnections(Node* wire) {
        if (!wire->wd->connsSet) setConnections(wire);
    }

    void findPowerFlow(Node* wire) {
        ensureConnections(wire);
        WireData* d = wire->wd;
        int flow = FLOW_IN_TO_FLOW_OUT[d->flowIn];
        if (flow >= 0) d->iFlowDir = flow;
        else if (d->connFlowDir >= 0) d->iFlowDir = d->connFlowDir;
    }

    void transmitPower(Node* wire) {
        WireData* d = wire->wd;
        int power = d->virtualPower - POWER_STEP;
        if (power < POWER_MIN) power = POWER_MIN;
        for (int k = 0; k < 4; k++) {
            int iDir = CARDINAL[d->iFlowDir][k];
            for (int i = d->heads[iDir]; i >= 0 && i < d->total && d->conns[i].dir == iDir; i++) {
                const Conn& c = d->conns[i];
                if (!c.offer) continue;
                if (offerPower(c.wire->wd, power, c.dir)) queueWire(c.wire);
            }
        }
    }

    void queueWire(Node* wire) {
        if (needsUpdate(wire->wd)) {
            updates.offer(wire, clampPower(wire->wd->virtualPower));
        } else {
            findPowerFlow(wire);
            transmitPower(wire);
        }
    }

    bool setPower(Node* wire) {
        WireData* d = wire->wd;
        if (d->removed) return false;
        if (worldBlock(w, wire->x, wire->y, wire->z) != BLOCK_REDSTONE_WIRE) return false;
        if (d->shouldBreak) {
            wirePop(w, wire->x, wire->y, wire->z);
            return false;
        }
        int old = d->currentPower;
        d->currentPower = clampPower(d->virtualPower);
        if (worldData(w, wire->x, wire->y, wire->z) == d->currentPower) return false;
        worldSetData(w, wire->x, wire->y, wire->z, (unsigned char)d->currentPower);
        int target = d->currentPower > 0 ? d->currentPower - 1 : 0;
        return old < target || target == 0;
    }

    void queueNeighbor(Node* n, Node* wire) {
        if (n->isWire() || n->id == 0) return;
        n->neighborWire = wire;
        updates.offer(n, wire->priority);
    }

    void queueNeighbors(Node* wire) {
        int forward = wire->wd->iFlowDir;
        int rightward = (forward + 1) & 3, backward = (forward + 2) & 3, leftward = (forward + 3) & 3;
        Node* front = getNeighbor(wire, forward);
        Node* right = getNeighbor(wire, rightward);
        Node* back  = getNeighbor(wire, backward);
        Node* left  = getNeighbor(wire, leftward);
        Node* below = getNeighbor(wire, DOWN);
        Node* above = getNeighbor(wire, UP);
        queueNeighbor(front, wire);
        queueNeighbor(back, wire);
        queueNeighbor(right, wire);
        queueNeighbor(left, wire);
        queueNeighbor(below, wire);
        queueNeighbor(above, wire);
        queueNeighbor(getNeighbor(front, rightward), wire);
        queueNeighbor(getNeighbor(back, leftward), wire);
        queueNeighbor(getNeighbor(front, leftward), wire);
        queueNeighbor(getNeighbor(back, rightward), wire);
        queueNeighbor(getNeighbor(front, DOWN), wire);
        queueNeighbor(getNeighbor(back, UP), wire);
        queueNeighbor(getNeighbor(front, UP), wire);
        queueNeighbor(getNeighbor(back, DOWN), wire);
        queueNeighbor(getNeighbor(right, DOWN), wire);
        queueNeighbor(getNeighbor(left, UP), wire);
        queueNeighbor(getNeighbor(right, UP), wire);
        queueNeighbor(getNeighbor(left, DOWN), wire);
        queueNeighbor(getNeighbor(front, forward), wire);
        queueNeighbor(getNeighbor(back, backward), wire);
        queueNeighbor(getNeighbor(right, rightward), wire);
        queueNeighbor(getNeighbor(left, leftward), wire);
        queueNeighbor(getNeighbor(below, DOWN), wire);
        queueNeighbor(getNeighbor(above, UP), wire);
    }

    void powerNetwork() {

        if (updating) return;
        updating = true;
        while (!updates.empty()) {
            Node* n = updates.poll();
            if (n->isWire()) {
                if (!needsUpdate(n->wd)) continue;
                findPowerFlow(n);
                transmitPower(n);
                if (setPower(n)) queueNeighbors(n);
            } else if (n->neighborWire) {
                worldNeighborChanged(w, n->x, n->y, n->z, BLOCK_REDSTONE_WIRE);
            }
        }
        updating = false;
    }

    void tryUpdate() {
        if (!search.empty()) {
            searchNetwork();
            depowerNetwork();
            powerNetwork();
        }
        if (updating) return;
        clearNodes();

        if (draining) return;
        draining = true;
        for (size_t i = 0; i < deferred.size(); i++) {
            const Deferred e = deferred[i];
            if (e.kind == 0) onWireUpdated(e.x, e.y, e.z);
            else if (e.kind == 1) onWireAdded(e.x, e.y, e.z);
            else onWireRemoved(e.x, e.y, e.z);
        }
        deferred.clear();
        draining = false;
    }

    bool deferIfUpdating(unsigned char kind, int x, int y, int z) {
        if (!updating) return false;
        Deferred e = { kind, x, y, z };
        deferred.push_back(e);
        return true;
    }

    void enter(World* world) { if (!updating) w = world; }

    void onWireUpdated(int x, int y, int z) {
        if (deferIfUpdating(0, x, y, z)) return;
        Node* wire = getOrAddNode(x, y, z);
        if (!wire->isWire()) return;
        invalidate();
        revalidateNode(wire);
        findRoots(wire);
        tryUpdate();
    }
    void onWireAdded(int x, int y, int z) {
        if (deferIfUpdating(1, x, y, z)) return;
        Node* wire = getOrAddNode(x, y, z);
        if (!wire->isWire()) return;
        wire->wd->added = true;
        invalidate();
        revalidateNode(wire);
        findRoot(wire, -1);
        tryUpdate();
    }
    void onWireRemoved(int x, int y, int z) {
        Node* wire = removeNode(x, y, z);

        if (!wire || !wire->isWire()) wire = newNode(x, y, z, BLOCK_REDSTONE_WIRE, true);
        wire->invalid = true;
        wire->wd->removed = true;
        if (updating && wire->wd->shouldBreak) return;

        if (deferIfUpdating(2, x, y, z)) return;
        invalidate();
        findRoot(wire, -1);
        tryUpdate();
    }
};

Handler s_handler;

}

namespace wire {
void notifyReach(World* w, int x, int y, int z) {

    static const signed char R[24][3] = {
        { -1, 0, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { 0, -1, 0 }, { 0, 1, 0 },
        { -1, 0, -1 }, { 1, 0, 1 }, { -1, 0, 1 }, { 1, 0, -1 },
        { -1, -1, 0 }, { 1, 1, 0 }, { -1, 1, 0 }, { 1, -1, 0 },
        { 0, -1, -1 }, { 0, 1, 1 }, { 0, 1, -1 }, { 0, -1, 1 },
        { -2, 0, 0 }, { 2, 0, 0 }, { 0, 0, -2 }, { 0, 0, 2 }, { 0, -2, 0 }, { 0, 2, 0 },
    };
    for (int i = 0; i < 24; i++) {
        const int cx = x + R[i][0], cy = y + R[i][1], cz = z + R[i][2];
        const unsigned char id = worldBlock(w, cx, cy, cz);
        if (id && id != BLOCK_REDSTONE_WIRE) worldNeighborChanged(w, cx, cy, cz, BLOCK_REDSTONE_WIRE);
    }
}
void onWireUpdated(World* w, int x, int y, int z) { s_handler.enter(w); s_handler.onWireUpdated(x, y, z); }
void onWireAdded(World* w, int x, int y, int z)   { s_handler.enter(w); s_handler.onWireAdded(x, y, z); }
void onWireRemoved(World* w, int x, int y, int z) { s_handler.enter(w); s_handler.onWireRemoved(x, y, z); }
}
