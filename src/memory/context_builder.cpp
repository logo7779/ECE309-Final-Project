// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    // TODO: total the tokens; if they fit, keep everything. Otherwise push
    // every unprotected item onto a MinHeap keyed on (drop_rank(role), index)
    // and pop/drop until the total fits or the heap is empty.
    //
    // Clues:
    //  * Heap entries:  MinHeap<std::pair<int, std::size_t>> heap;
    //    std::pair compares .first, then .second, which is exactly
    //    "lowest rank first, then oldest first".
    //  * "The last keep_recent items" start at index items.size() - keep_recent,
    //    but these are unsigned: if keep_recent > items.size() that
    //    subtraction wraps around to a huge number. Handle that case first.
    //  * A vector<bool> keep(items.size(), true) makes the final pass easy:
    //    collect the indices still marked true, in ascending order.
    //  * total_tokens is the sum of the KEPT items; over_budget is
    //    total_tokens > budget.
    ContextPlan context;
    std::vector<bool> keep(items.size(), true);
    if(keep_recent >= items.size()){
        for(std::size_t i =0; i< items.size(); i++){
            context.keep.push_back(i);
            context.total_tokens += items[i].tokens;
        }
    }
    else if (keep_recent < items.size()){
        for(std::size_t k =0; k< items.size(); k++){
                context.keep.push_back(k);
                context.total_tokens += items[k].tokens;
            }
    }
    if(context.total_tokens<= budget){
        return context;
    }
    else{
        MinHeap<std::pair<int,std::size_t>> heap;
        for(std::size_t j =0; j< items.size(); j++){
            if(!(items[j].role == Role::System || items[j].pinned || j>= items.size()-keep_recent)){
                heap.push({drop_rank(items[j].role),j});
            }
        }
        while(context.total_tokens >budget && !heap.empty() ){
            auto pair = heap.top();
            auto index = pair.second;
            heap.pop();
            keep[index] = false;
            context.total_tokens -= items[index].tokens;
        }
        context.keep.clear();
        for(std::size_t l = 0; l<items.size();l++){
            if(keep[l]){
                context.keep.push_back(l);
            }
        }
        if(context.total_tokens > budget){
            context.over_budget = true;
        }
        else{
            context.over_budget = false;
        }
        return context;
    }
}
