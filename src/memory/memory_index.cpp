// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"
#include <iostream> //DEBUG ONLY
MemoryIndex::~MemoryIndex() {
    // TODO: free every node (post-order: both children before the node).
    MemoryIndex::destroy(root_);
}

bool MemoryIndex::insert(MemoryRecord rec) {
    // TODO: walk down from root_ (smaller ids left, larger right). Equal id:
    // return false and change nothing. Otherwise attach a new Node where the
    // walk fell off the tree, ++count_, return true.
    // Clue: memory ids arrive as 1, 2, 3, ..., so the tree is one long right
    // spine. A loop handles 5,000 nodes easily; so does recursion.
    if(root_ == nullptr){ //does the tree have a root yet?
        root_ = new Node{std::move(rec),nullptr, nullptr};
        ++count_;
        return true; //finished
    }
    Node* current_node = root_;
    Node* old_parent;
    bool left = false;
    bool right = false;
    while(current_node != nullptr){
        if(rec.id == current_node->rec.id){ //id exists already
            return false; //break loop
        }
        else if(rec.id < current_node->rec.id){ //rec is less than
            old_parent = current_node;
            current_node = current_node->left;
            if(current_node == nullptr){
                left = true;
            }
        }
        else{ //rec is greater than
            old_parent = current_node;
            current_node = current_node->right;
            if(current_node == nullptr){
                right = true;
            }
        }
    }
    Node* new_rec = new Node{std::move(rec), nullptr, nullptr};
    if(left){
        old_parent->left = new_rec;
    }
    if(right){
        old_parent->right = new_rec;
    }
    ++count_;
    return true;
    
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    // TODO
    if(root_ == nullptr){
        return nullptr;
    }
    Node* current_search = root_;
    while(current_search != nullptr){
        if(current_search->rec.id == id){
            return &current_search->rec;
        }
        else if(current_search->rec.id > id){
            current_search = current_search->left;
        }
        else{
            current_search = current_search->right;
        }
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    // TODO: leaf, one child, two children (use the in-order successor or
    // predecessor). Spec Appendix C draws all three.
    // Clue: the successor (leftmost node of the right subtree) has no left
    // child but MAY have a right child: that child takes its place.
    // Clue: --count_ exactly once per successful remove. Counting inside
    // the helper AND here double-counts the two-children case.
    // Clue: when the removed node is the root, root_ itself must change.
    bool removed = false; // initialize to pass by reference
    root_ = remove_node(root_, id, &removed); //update root automatically if needed, otherwise will preserve
   // std::cout << "Remove returned flag: " << removed << '\n'; //DEBUG ONLY
    if(removed == true){
        --count_;
        return true;
    }
    else{
        return false;
    }
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    // TODO: empty tree = 0, one node = 1, otherwise 1 + the taller child.
    return height_of(root_);
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    // TODO: left subtree, then fn(node->rec), then right subtree.
    in_order(root_, fn);
}

void MemoryIndex::clear() {
    // TODO
    // Clue: after freeing the nodes, set root_ = nullptr and count_ = 0, or
    // the destructor frees them a second time.
    MemoryIndex::destroy(root_);
    root_ = nullptr;
    count_ = 0;
}
