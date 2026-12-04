// include/util/min_heap.h
//
// YOU IMPLEMENT (this whole file; it is a template, so the code lives in the
// header). Spec §4.1.
//
// A binary MIN-heap stored in an array (a std::vector), plus top_k(), which
// uses a size-k min-heap to pick the k largest items in O(n log k).
//
// Rules for this file:
//   * Write sift-up and sift-down yourself.
//   * Do NOT use std::priority_queue, std::make_heap / push_heap / pop_heap /
//     sort_heap, std::sort / stable_sort / partial_sort / nth_element, or
//     std::set / multiset / map / multimap (full list: spec §7.3).
//   * std::vector is fine as the storage array; std::swap, std::reverse and
//     std::pair are fine too.
//
// `Less` is a "less-than" function object, exactly like the one std::sort
// takes: less(a, b) is true when a should come before b. The heap keeps the
// SMALLEST element (by less) at the top.

#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T, typename Less = std::less<T>>
class MinHeap {
public:
    explicit MinHeap(Less less = Less()) : less_(std::move(less)) {}

    // Adds value. O(log n).
    void push(T value) {
        // TODO: append to data_, then sift the new element up.
        // Clue: compare with less_(a, b), never a < b. Some element types
        // (e.g. the provided memory_store.cpp's Scored struct) have no
        // operator<, and a min-heap of std::greater must still work.
        std::size_t new_data_index = data_.size();
        data_.push_back(value);
        sift_up(new_data_index);
    }

    // The smallest element. Throws std::out_of_range if empty. O(1).
    const T& top() const {
        // TODO
        if( data_.empty()){
            throw std::out_of_range("MinHeap::top is empty");
        }
        else{
            return data_[0];
        }
    }

    // Removes and returns the smallest element. Throws std::out_of_range if
    // empty. O(log n).
    T pop() {
        // TODO: save the root, move the last element to the root, shrink,
        // sift down, return the saved root.
        // Clue: check empty() first. With one element, there is no "last
        // element" to move: just take it and pop_back().
        // Clue: T result = std::move(data_[0]); then move the last element
        // into slot 0 (moving avoids copying big strings).
        if(data_.empty()){
            throw std::out_of_range("MinHeap::pop The tree is empty");
        }
        T root = std::move(data_[0]);
        if(data_.size() == 1){
            data_.pop_back();
            return root;
        }
        data_[0] = std::move(data_[data_.size()-1]); //move last element to the top
        data_.pop_back();
        sift_down();
        return root;
    }

    std::size_t size() const noexcept { return data_.size(); }
    bool        empty() const noexcept { return data_.empty(); }
    void        clear() noexcept { data_.clear(); }

private:
    // ===== YOUR HELPERS AND MEMBERS =====
    // Children of index i are 2i+1 and 2i+2; its parent is (i-1)/2.
    // Suggested: void sift_up(std::size_t i);  void sift_down(std::size_t i);
    // Clue: use std::size_t (not int) for indices, or -Wsign-compare warns
    // every time you compare with data_.size(). Careful: (i-1)/2 with i == 0
    // underflows, so sift_up must stop at i == 0.
    // Clue: in sift_down, the right child may not exist: check
    // 2*i+2 < data_.size() before reading it. Swap with the SMALLER child.
    void sift_up(std::size_t array_index){
        while(array_index != 0){ //only run while the working index is positive
            std::size_t pre_index = array_index; //save start
            T child = data_[array_index];//get child
            std::size_t parent = (array_index - 1) /2;//find parent index
            array_index = parent;//set it as new index so we travel up the tree
            if (less_(child, data_[parent])){//do the comparison
                T temp = data_[parent];//save parent data
                data_[array_index] = child;//move child up to parent
                data_[pre_index] = temp;//bring parent down to child
            }
            else{
                break;//no swap necessary :)
            }
        }
    }
    void sift_down(void){
        unsigned int parent_index = 0;
        while(true){ //only a start condition to begin and maintain loop
            unsigned int left_child = 2*parent_index +1;
            unsigned int right_child = 2*parent_index +2;
            if(!(left_child < data_.size())){ //re-check to ensure it exists
                break; //no children exist
            }
            if(!(right_child < data_.size())){ //if right child doesnt exist
                if(less_(data_[left_child],data_[parent_index])){
                    std::swap(data_[left_child],data_[parent_index]);
                    break; // we are at the bottom of the tree
                }
                else{
                    break;
                }
            }
            else{ //if both children exist
                if(less_(data_[left_child],data_[right_child])){
                    if(less_(data_[left_child],data_[parent_index])){
                        std::swap(data_[left_child],data_[parent_index]);
                        parent_index =left_child;
                    }
                    else
                        break; //something went wrong
                }
                else{
                    if(less_(data_[right_child],data_[parent_index])){
                        std::swap(data_[right_child],data_[parent_index]);
                        parent_index =right_child;
                    }
                    else
                        break; //somethign went wrong
                }   
            }
        }
    }
    std::vector<T> data_;
    Less           less_;
};

// Returns the k LARGEST items of `items` (by `less`), largest first.
//   * k == 0 or items empty -> empty result
//   * k >= items.size()     -> every item, largest first
// Must keep a MinHeap of at most k items (the k largest seen so far, with
// the smallest of them on top), so it runs in O(n log k) time and O(k) extra
// space. Items that compare equal may come out in any order.
template <typename T, typename Less = std::less<T>>
std::vector<T> top_k(const std::vector<T>& items, std::size_t k, Less less = Less()) {
    // TODO: keep a MinHeap<T, Less> of at most k items. For each item: if
    // the heap has fewer than k items, push it; otherwise, if the heap's top
    // is less than the item, pop the top and push the item. At the end, pop
    // everything (smallest first) and return it reversed.
    //
    // Clues:
    //  * k == 0: return {} BEFORE the loop (top() on an empty heap throws).
    //  * Build the heap WITH the comparator:  MinHeap<T, Less> heap(less);
    //    Writing  MinHeap<T, Less> heap;  fails for lambdas ("use of deleted
    //    function ... lambda") because a lambda can't be default-constructed.
    //  * "top is less than the item" means  less(heap.top(), item),  not
    //    heap.top() < item.  Read less(a, b) as "a is WORSE than b": the heap
    //    keeps the k best items with the worst of them on top.
    //  * std::reverse (from <algorithm>) flips a vector.
    if(k==0){ //see if we should even make the heap forst
        return {};
    }
    MinHeap<T,Less> heap(less);
    std::vector<T> return_items; //return array
    for(std::size_t i=0; i<items.size();i++){ //push items into heap
        if(i<k){
            heap.push(items[i]); //push items into heap
        }
        else{//once i<k, we need to check values so we only keep the largest ones
            if(less(heap.top(),items[i])){
                heap.pop();
                heap.push(items[i]);
            }
        }
    }
    while(!heap.empty()){
        return_items.push_back(heap.top()); //add item to be returned
        heap.pop(); //empty the heap
    }
    std::reverse(return_items.begin(),return_items.end()); // reverse the array so we have largest first
    return return_items;
}
