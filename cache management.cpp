#include <iostream>
#include <unordered_map>
#include <list>
#include <queue>
#include <fstream>
using namespace std;

// ─────────────────────────────────────────────
// ABSTRACT BASE CLASS
// ─────────────────────────────────────────────
class Cache {
protected:
    int capacity, hits, misses;
public:
    Cache(int cap) : capacity(cap), hits(0), misses(0) {}
    virtual int  get(int key)            = 0;
    virtual void put(int key, int value) = 0;
    virtual void displayState()    const = 0;
    void printStats() const {
        int total = hits + misses;
        double r = total ? (100.0 * hits / total) : 0.0;
        cout << "Hits: " << hits << " | Misses: " << misses
             << " | Hit Ratio: " << r << "%" << endl;
    }
    virtual ~Cache() = default;
};

// ─────────────────────────────────────────────
// LRU CACHE
// ─────────────────────────────────────────────
class LRUCache : public Cache {
private:
    // Doubly linked list: Head = MRU, Tail = LRU
    list<pair<int,int>> cacheList;
    // Hash map: key --> list iterator (O(1) node access)
    unordered_map<int, list<pair<int,int>>::iterator> cacheMap;

public:
    LRUCache(int capacity) : Cache(capacity) {}

    int get(int key) override {
        if (cacheMap.find(key) == cacheMap.end()) {
            misses++;
            return -1;  // Cache MISS
        }
        // Cache HIT: move node to front (most recently used)
        cacheList.splice(cacheList.begin(), cacheList, cacheMap[key]);
        hits++;
        return cacheMap[key]->second;
    }

    void put(int key, int value) override {
        if (cacheMap.count(key)) {
            // Key exists: update value and move to front
            cacheMap[key]->second = value;
            cacheList.splice(cacheList.begin(), cacheList, cacheMap[key]);
            return;
        }
        if ((int)cacheList.size() == capacity) {
            // Cache FULL: evict Least Recently Used (tail)
            auto lru = cacheList.back();
            cacheMap.erase(lru.first);
            cacheList.pop_back();
        }
        // Insert new entry at front (most recently used)
        cacheList.push_front({key, value});
        cacheMap[key] = cacheList.begin();
    }

    void displayState() const override {
        cout << "LRU Cache State (MRU -> LRU): ";
        for (auto& p : cacheList)
            cout << "[" << p.first << ":" << p.second << "] ";
        cout << endl;
    }
};

// ─────────────────────────────────────────────
// LFU CACHE
// ─────────────────────────────────────────────
class LFUCache : public Cache {
private:
    int minFreq;

    unordered_map<int, int>       keyValue;    // key --> value
    unordered_map<int, int>       keyFreq;     // key --> frequency
    unordered_map<int, list<int>> freqBucket;  // freq --> list of keys (LRU order)
    unordered_map<int, list<int>::iterator> keyIter; // key --> iterator in bucket

    void touch(int key) {
        int f = keyFreq[key]++;
        freqBucket[f].erase(keyIter[key]);
        if (freqBucket[f].empty()) {
            freqBucket.erase(f);
            if (minFreq == f) minFreq++;
        }
        freqBucket[f + 1].push_front(key);
        keyIter[key] = freqBucket[f + 1].begin();
    }

public:
    LFUCache(int capacity) : Cache(capacity), minFreq(0) {}

    int get(int key) override {
        if (!keyValue.count(key)) { misses++; return -1; }
        touch(key);
        hits++;
        return keyValue[key];
    }

    void put(int key, int value) override {
        if (capacity <= 0) return;
        if (keyValue.count(key)) {
            keyValue[key] = value;
            touch(key);
            return;
        }
        if ((int)keyValue.size() == capacity) {
            // Evict LFU entry (LRU among ties in minFreq bucket)
            auto& lst   = freqBucket[minFreq];
            int evict   = lst.back();
            lst.pop_back();
            if (lst.empty()) freqBucket.erase(minFreq);
            keyValue.erase(evict);
            keyFreq.erase(evict);
            keyIter.erase(evict);
        }
        // Insert new key with frequency 1
        keyValue[key] = value;
        keyFreq[key]  = 1;
        minFreq       = 1;
        freqBucket[1].push_front(key);
        keyIter[key]  = freqBucket[1].begin();
    }

    void displayState() const override {
        cout << "LFU Cache (key:value [freq]): ";
        for (auto& [k, v] : keyValue)
            cout << "[" << k << ":" << v << " f=" << keyFreq.at(k) << "] ";
        cout << endl;
    }
};

// ─────────────────────────────────────────────
// FIFO CACHE
// ─────────────────────────────────────────────
class FIFOCache : public Cache {
private:
    queue<int>             insertOrder;  // tracks insertion sequence
    unordered_map<int,int> cacheMap;     // key --> value

public:
    FIFOCache(int capacity) : Cache(capacity) {}

    int get(int key) override {
        if (!cacheMap.count(key)) { misses++; return -1; }
        hits++;
        return cacheMap[key];  // FIFO does NOT update order on access
    }

    void put(int key, int value) override {
        if (cacheMap.count(key)) {
            cacheMap[key] = value;  // update value; order unchanged
            return;
        }
        if ((int)cacheMap.size() == capacity) {
            // Evict oldest entry (front of queue)
            int oldest = insertOrder.front();
            insertOrder.pop();
            cacheMap.erase(oldest);
        }
        cacheMap[key] = value;
        insertOrder.push(key);
    }

    void displayState() const override {
        cout << "FIFO Cache: ";
        for (auto& [k, v] : cacheMap)
            cout << "[" << k << ":" << v << "] ";
        cout << endl;
    }
};

// ─────────────────────────────────────────────
// CACHE SIMULATOR
// ─────────────────────────────────────────────
class CacheSimulator {
    Cache* cache;
    int totalAccesses = 0;

public:
    CacheSimulator(Cache* c) : cache(c) {}

    void access(int key, int value = -1, bool isWrite = false) {
        totalAccesses++;
        if (isWrite) {
            cache->put(key, value);
            cout << "PUT [" << key << "=" << value << "]" << endl;
        } else {
            int result = cache->get(key);
            if (result == -1)
                cout << "GET [" << key << "] --> MISS" << endl;
            else
                cout << "GET [" << key << "] --> HIT  (value=" << result << ")" << endl;
        }
        cache->displayState();
    }

    void runSequenceFromFile(const string& filename) {
        ifstream fin(filename);
        if (!fin) { cout << "[!] File not found: " << filename << endl; return; }
        char op; int key, val;
        while (fin >> op >> key) {
            if (op == 'G') access(key, -1, false);
            else           { fin >> val; access(key, val, true); }
        }
    }

    void report() const {
        cout << "\n===== STATISTICS =====" << endl;
        cache->printStats();
    }
};

// ─────────────────────────────────────────────
// MENU AND MAIN
// ─────────────────────────────────────────────
void printMenu() {
    cout << "\n========== CACHE MANAGER MENU ==========" << endl;
    cout << " 1. GET  (read from cache)"                 << endl;
    cout << " 2. PUT  (write to cache)"                  << endl;
    cout << " 3. Display Cache State"                    << endl;
    cout << " 4. Run Access Sequence from File"          << endl;
    cout << " 5. Show Statistics"                        << endl;
    cout << " 0. Exit"                                   << endl;
    cout << "=========================================" << endl;
    cout << "Enter choice: ";
}

Cache* selectPolicy(int capacity) {
    cout << "\nSelect Cache Replacement Policy:" << endl;
    cout << " 1. LRU (Least Recently Used)"     << endl;
    cout << " 2. LFU (Least Frequently Used)"   << endl;
    cout << " 3. FIFO (First In First Out)"      << endl;
    cout << "Enter choice: ";
    int ch; cin >> ch;
    switch (ch) {
        case 1: cout << "[LRU selected]\n";  return new LRUCache(capacity);
        case 2: cout << "[LFU selected]\n";  return new LFUCache(capacity);
        case 3: cout << "[FIFO selected]\n"; return new FIFOCache(capacity);
        default: cout << "Invalid. Defaulting to LRU.\n"; return new LRUCache(capacity);
    }
}

int main() {
    cout << "======================================\n";
    cout << "  CACHE MEMORY MANAGEMENT SYSTEM\n";
    cout << "  KIT | Data Structures | C++17\n";
    cout << "======================================\n";

    int capacity;
    cout << "\nEnter cache capacity: ";
    cin >> capacity;

    Cache* cache = selectPolicy(capacity);
    CacheSimulator sim(cache);

    int choice;
    do {
        printMenu();
        cin >> choice;
        switch (choice) {
            case 1: {
                int key;
                cout << "Enter key to GET: "; cin >> key;
                sim.access(key, -1, false);
                break;
            }
            case 2: {
                int key, val;
                cout << "Enter key: "; cin >> key;
                cout << "Enter value: "; cin >> val;
                sim.access(key, val, true);
                break;
            }
            case 3:
                cache->displayState();
                break;
            case 4: {
                string filename;
                cout << "Enter filename: "; cin >> filename;
                sim.runSequenceFromFile(filename);
                break;
            }
            case 5:
                sim.report();
                break;
            case 0:
                cout << "\n[*] Saving statistics...\n";
                sim.report();
                cout << "[*] Exiting. Goodbye!\n";
                break;
            default:
                cout << "[!] Invalid choice. Try again.\n";
        }
    } while (choice != 0);

    delete cache;
    return 0;
}