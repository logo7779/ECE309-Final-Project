// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // TODO
    // Clue: use unique_tokens(text), not tokenize(text): a word that appears
    // twice in one document must post its doc_id only once.
    auto unique = unique_tokens(text);
    for(const auto& token : unique){
        if(std::find(postings_[token].begin(),postings_[token].end(), doc_id) == postings_[token].end()){
            postings_[token].push_back(doc_id);
        }
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    // TODO
    // Clue: the map's keys are std::string, so find(word) with a
    // string_view does not compile in C++17: use find(std::string(word)).
    // Return the address of the vector inside the map (&it->second).
    auto it = postings_.find(std::string(word));
    if(it == postings_.end()){
        return nullptr;
    }
    else{
        return &it->second;
    }
}

std::size_t SkillIndex::word_count() const noexcept {
    // TODO
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    // TODO: score documents using only the posting lists of the query's
    // words, then rank with top_k().
    // Clues:
    //  * Count with  std::unordered_map<std::size_t, std::size_t> score;
    //    walking the posting list of each word of unique_tokens(query)
    //    (a repeated query word counts once).
    //  * Put (score, doc_id) pairs in a vector and call top_k with a
    //    comparator meaning "a is WORSE than b": lower score is worse; with
    //    equal scores the LARGER doc_id is worse.
    //  * Don't copy the lambda in skill_index_linear.cpp: that one is a
    //    std::sort order ("a comes first"), the opposite direction.
    auto unique_word= unique_tokens(query);//break query apart into individual words
    std::unordered_map<std::size_t, std::size_t> word_scores;
    for(const auto& id : unique_word){
        if(postings_.find(id) != postings_.end()){ //if word exists in map
            auto found_word = postings_.find(id);
            for(const auto& word : found_word->second){// get doc_ids out from map
                word_scores[word]++; //increment for each doc_id that exists
            }
        }
    }
    std::vector<std::pair<std::size_t, std::size_t>> word_doc_list; //vector pair to send to top_k
    for(const auto& j : word_scores){//loop through completed map
        word_doc_list.push_back({j.second,j.first}); // push stuff into the order top_k needs it
    }
    std::vector<std::pair<std::size_t, std::size_t>> top_k_value = top_k(  
        word_doc_list, k, [](const std::pair<std::size_t, std::size_t>& a,
            const std::pair<std::size_t, std::size_t>& b){ //lambda stuff
                if(a.first < b.first){
                    return a.first < b.first;
                }
                if(a.first == b.first){
                    return a.second > b.second;
                }
                else{
                    return false;
                }
            });
    std::vector<std::size_t> return_values;
    for(const auto& values : top_k_value){
            return_values.push_back(values.second);
    }
    return return_values;
}
