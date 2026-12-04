// include/util/lru_cache.h
//
// YOU IMPLEMENT (this whole file; it is a template). Spec §4.2.
//
// A fixed-capacity cache that evicts the Least Recently Used entry.
// Both get() and put() must be O(1) (expected), so it is built from two
// structures that point at the same nodes:
//
//   std::unordered_map<Key, Node*>   finds a key's node in O(1)
//   a doubly linked list of Nodes    keeps recency order:
//        head_ = most recently used ... tail_ = least recently used
//
// Rules for this file:
//   * Write the doubly linked list yourself (Node with prev/next pointers,
//     new/delete inside this class only). Do NOT use std::list, std::deque
//     or std::forward_list (don't even #include their headers), or a
//     std::vector you shift around (spec §7.3).
//   * std::unordered_map is allowed (and expected) for the key -> Node* index.
//   * No leaks, no double frees: ASan runs on every test.

#pragma once
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value, typename Hash = std::hash<Key>>
class LruCache {
public:
    struct Stats {
        std::size_t hits = 0;        // get() found the key
        std::size_t misses = 0;      // get() did not find the key
        std::size_t evictions = 0;   // put() removed the LRU entry to make room
    };

    // A cache holding at most `capacity` entries. Capacity 0 is legal: such a
    // cache never stores anything (every get() is a miss).
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Frees every node.
    ~LruCache() { clear(); }

    // Copying a cache of raw-pointer nodes is not needed; forbid it.
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Hit: marks the entry most recently used, counts a hit, and returns a
    //      pointer to its value (valid until the next put/erase/clear).
    // Miss: counts a miss and returns nullptr.
    const Value* get(const Key& key) {
        // TODO
        // Clue: look keys up with  auto it = map_.find(key);  and compare
        // with map_.end(). Do NOT use map_[key] to look up: on a miss it
        // INSERTS the key (with a nullptr node), size() grows, and a later
        // put() crashes far away from the real bug.
        auto it = map_.find(key); //look for key
        if(it == map_.end()){ //key does not exist in the table
            ++stats_.misses;//increment misses
            return nullptr;//return nullptr
        }
        else{//found the key
            ++stats_.hits;//increment hits
            move_to_front(it->second);//move found key to front for recency
            return &it->second->value;//return its ptr
        }
    }

    // Key present: replaces its value and marks it most recently used (no
    //   eviction, no hit/miss counted).
    // Key absent: if the cache is full, evicts the least recently used entry
    //   (counting one eviction), then inserts the new entry as most recently
    //   used. With capacity 0, does nothing.
    void put(const Key& key, Value value) {
        // TODO
        // Clue (eviction): victim = tail_; unlink it; erase victim->key from
        // the map; THEN delete victim. Reading victim->key after delete is a
        // heap-use-after-free (ASan may show it as a SEGV inside hashtable
        // code: look for the first stack frame in lru_cache.h).
        // Clue: create nodes with  new Node{key, std::move(value), nullptr, nullptr}.
        if(capacity_ == 0){ //cache holds no values
            return; //finished
        }
        auto it = map_.find(key);
        if(it != map_.end()){//found the key in map_
            it->second->value = value; //update its value to the new one
            move_to_front(it->second); //move to front for recency
            return; //finished
        }
        if(map_.size() < capacity_){ // cache is not full and didnt find the key
            Node* new_node = new Node{key, std::move(value), nullptr, nullptr};
            push_front(new_node);
            map_.emplace(key, new_node);
        }
        else{//cache is full
            Node* victim = tail_; //identify least recently used
            unlink(victim); //unlink from cache
            map_.erase(victim->key); //erase key from the map
            delete victim; //delete the node
            ++stats_.evictions; //increment bc we 'evicted' the victim
            Node* new_node = new Node{key, std::move(value), nullptr, nullptr}; //new node for the new key and value
            push_front(new_node); //add new node to the front of recency list
            map_.emplace(key, new_node); //add the key and node to the map
        }
    }

    // True if the key is cached. Does NOT change recency or stats.
    bool contains(const Key& key) const {
        // TODO
        // Clue: this function is const, so map_[key] does not even compile
        // ("discards qualifiers"). Use map_.find(key) != map_.end() or
        // map_.count(key).
        if(map_.find(key) != map_.end()){
            return true; //the key exists in the map
        }
        else
            return false; //the key doesnt exist in the map
    }

    // Removes the key if present (not an eviction). Returns whether it was.
    bool erase(const Key& key) {
        // TODO
        auto it = map_.find(key);
        if(it == map_.end()){
            return false; //key doesnt exist in map
        }
        Node* erase_this = it->second;
        unlink(erase_this); //unlink Node from list
        map_.erase(key); //remove key from map
        delete erase_this;
        return true;
    }

    // Removes every entry. Stats are kept.
    void clear() {
        Node* n = head_;
        // TODO: delete every node, empty the map, reset head_/tail_.
        // Clue: save n->next in a local BEFORE  delete n;  a loop like
        //   for (Node* n = head_; n; n = n->next) delete n;
        // reads n->next from freed memory.
        while(n != nullptr){
            Node* temp = n->next;
            delete n;
            n = temp;
        }
        head_ = nullptr;
        tail_ = nullptr;
        map_.clear();
    }

    std::size_t size() const noexcept { return map_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    Stats       stats() const noexcept { return stats_; }

    // Keys from most to least recently used, by walking the list from head_.
    // Used by the tests to check your recency order.
    std::vector<Key> keys_mru_to_lru() const {
        std::vector<Key> out;
        for (Node* n = head_; n != nullptr; n = n->next) out.push_back(n->key);
        return out;
    }

private:
    struct Node {
        Key   key;
        Value value;
        Node* prev;
        Node* next;
    };

    // ===== YOUR HELPERS AND MEMBERS =====
    // Suggested helpers: unlink(Node*), push_front(Node*), move_to_front(Node*).
    // Clue for unlink(n): four cases. If n has a prev, prev->next skips n,
    // otherwise n was head_ and head_ moves to n->next. Likewise, if n has
    // a next, next->prev skips n, otherwise n was tail_ and tail_ moves to
    // n->prev. Unlinking the only node leaves head_ == tail_ == nullptr.
    // Spec Appendix B lists every pointer write.
    void unlink(Node* p){
        if(p->prev == nullptr && p->next == nullptr){ //updating head pointer and its next
            head_ = nullptr;
            tail_ = nullptr;
        }
        else if(p->prev == nullptr){
            head_ = p->next;
            p->next->prev = nullptr;
            p->next = nullptr;
        }
        else if(p->next == nullptr){//updating tail pointer and its previous
            tail_ = p->prev;
            p->prev->next = nullptr;
            p->prev = nullptr;
        }
        else{ //else update its prv and next then clear its link
            p->prev->next = p->next;
            p->next->prev = p->prev;
            p->next= nullptr;
            p->prev = nullptr;
        }
    }
    void push_front(Node* node){
        if(head_ == nullptr){
            tail_ = node;
            node->next = head_;
            head_ = node;
            node->next = nullptr;
            node->prev = nullptr;
        }
        else{
            node->next = head_;
            head_ = node;
            node->next->prev = node;
            node->prev = nullptr;
        }
    }
    void move_to_front(Node* new_front){
        if(head_ == new_front){
            return;
        }
        unlink(new_front);
        push_front(new_front);
    }
    std::unordered_map<Key, Node*, Hash> map_;
    Node*       head_ = nullptr;
    Node*       tail_ = nullptr;
    std::size_t capacity_;
    Stats       stats_;
};
