// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <iostream>
#include <random>//benchmarks
#include <chrono>//benchmarks
#include <algorithm>//benchmarks
// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    /*std::cout << "50: " << (t.find(50) != nullptr) << '\n';
std::cout << "30: " << (t.find(30) != nullptr) << '\n';
std::cout << "70: " << (t.find(70) != nullptr) << '\n';
std::cout << "60: " << (t.find(60) != nullptr) << '\n';
std::cout << "80: " << (t.find(80) != nullptr) << '\n';
std::cout << "Size: " << t.size() << '\n';*/ //DEBUG ONLY
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================
TEST(heap_throwing_empty){//test 1
    MinHeap<int> empty;
    CHECK_THROWS(empty.top(), std::out_of_range);
    CHECK_THROWS(empty.pop(), std::out_of_range);
}
TEST(heap_top_k_edge_excepts){ //test 2
    std::vector<int> tester = {3,10,4,15,22,9};
    CHECK_EQ(top_k(tester, 0, [](const int a,
    const int b){ //lambda stuff
        return a < b;
    }), (std::vector<int>{}));
    CHECK_EQ(top_k(tester, 3, [](const int a,
    const int b){ //lambda stuff
        return a < b;
    }), (std::vector<int>{22,15,10}));
    CHECK_EQ(top_k(tester, 10, [](const int a,
    const int b){ //lambda stuff
        return a < b;
    }), (std::vector<int>{22,15,10,9,4,3}));
}
TEST(lru_capacity_and_updating){//test 3
    LruCache<std::string, int> tester(2);
    tester.put("a", 10);
    tester.put("a", 20); //seeing if value overwrites properly
    CHECK(tester.get("a") != nullptr);
    CHECK_EQ(*tester.get("a"), 20);
    LruCache<std::string, int> tester2(0);
    tester2.put("a",10);
    tester2.put("b", 15);
    tester2.put("c",20);
    CHECK_EQ(tester2.contains("b"), false);
    LruCache<std::string, int> tester3(1);
    tester3.put("a", 4);
    tester3.put("b", 5);
    CHECK_EQ(tester3.contains("a"), false);
    CHECK_EQ(tester3.contains("b"), true);
}
TEST(lru_erase_bunches){//test 4 1/3 of the way there ;_;
    LruCache<std::string, int> tester(3);
    tester.put("a", 1); //a 
    tester.put("b",2);// b, a
    tester.put("c",3); // c, b, a ordering
    tester.erase("c");// b, a ordering
    CHECK(!tester.contains("c"));
    tester.put("c",3); //re-add to check middle removal 
    tester.erase("b"); // c, a ordering
    CHECK(!tester.contains("b")); // check middle removal
    tester.put("b", 2); //b , c , a ordering
    tester.erase("a");
    CHECK(!tester.contains("a"));// check tail removal
}
TEST(lru_statistical){ // test 5
    LruCache<std::string, int> tester(2);
    tester.put("a", 1);
    tester.put("b", 2); //b, a ordering
    tester.get("a"); // a, b ordering now hits = 1
    tester.get("m"); //a, b ordering now misses = 1
    tester.put("c", 3); // a, c ordering now
    CHECK(tester.stats().hits == 1);
    CHECK(tester.stats().misses == 1);
    CHECK(tester.stats().evictions == 1);
}
TEST(bst_removal_all_case){//test 6, getting closer ;)
    MemoryIndex node;
    node.insert(MemoryRecord{8, "eight"});
    node.insert(MemoryRecord{4,"four"});
    node.insert(MemoryRecord{12,"twelve"});
    node.insert(MemoryRecord{16, "sixteeen"});
    node.remove(4);
    CHECK(node.find(4) == nullptr);//leaf removal
    node.insert(MemoryRecord{6, "six"});
    node.insert(MemoryRecord{2,"two"});
    node.remove(12);
    CHECK(node.find(12)==nullptr);//one child removal
    CHECK(node.find(16)!=nullptr); //make sure child is reconnected
    node.remove(8);
    CHECK(node.find(8)==nullptr); //root removal
    CHECK(node.insert({16,"sixteen"})==false);//duplicate test
}
TEST(bst_order_and_height){//test 7
    MemoryIndex node;
    for(int i = 1; i<=10;i++){
        node.insert(MemoryRecord{static_cast<std::uint64_t>(i),std::to_string(i)});
    }
    CHECK(node.height()==10); //linear insertion height == # of insertions 
    node.clear();
    node.insert(MemoryRecord{5, "five"});
    node.insert(MemoryRecord{2, "two"});
    node.insert(MemoryRecord{8,"eight"});
    node.insert(MemoryRecord{4, "four"});
    node.insert(MemoryRecord{6,"six"});
    node.insert(MemoryRecord{1, "one"});
    node.insert(MemoryRecord{3,"three"});
    node.insert(MemoryRecord{10, "ten"});
    node.insert(MemoryRecord{9,"nine"});
    node.insert(MemoryRecord{7,"seven"});
    CHECK(node.height() < 10);//different insertion should equal different height
    std::vector<std::uint64_t> ids;
    node.for_each_in_order([&ids](const MemoryRecord& record){
        ids.push_back(record.id);
    });
    CHECK_EQ(ids, (std::vector<std::uint64_t> {1,2,3,4,5,6,7,8,9,10}));
}
TEST(ctx_protec_budget){//test 8 2/3 done ;_;
    std::vector<ContextItem> testing ={{Role::Tool, 5,false},{Role::Assistant,6,false},
    {Role::User, 7, false},{Role::System,8,false},{Role::User,9,true},
    {Role::Assistant,10,false}};//initialize, 45 tokens total 
    auto tested_context = select_context(testing,40,1);
    CHECK_EQ(tested_context.keep, (std::vector<std::size_t>{1,2,3,4,5}));//see that tools was dropped
    CHECK_EQ(tested_context.total_tokens, (std::size_t {40})); // we should perfectly match the budget
    CHECK_EQ(tested_context.over_budget, false);//not over budget
    tested_context = select_context(testing, 25, 1);//over budget with just protected items
    CHECK_EQ(tested_context.over_budget, true); // 27>25
    CHECK_EQ(tested_context.total_tokens, (std::size_t {27}));// 8+9+10 = 27
    CHECK_EQ(tested_context.keep, (std::vector<std::size_t>{3,4,5})); // only protected jept
}
TEST(pol_all_policy_cases){//test 9 75% done ;_; :-:
    AllowlistPolicy tester({"python3"}); //allowed in read me :)
    CommandRequest allows{"python3",{}, "test9.1"};
    CommandRequest deni{"rm",{},"test9.2"};
    auto helper =tester.evaluate(allows);
    CHECK_EQ(helper.kind, Decision::Kind::Allow); //this one should be allowed
    helper = tester.evaluate(deni);
    CHECK_EQ(helper.kind, Decision::Kind::Deny); // this one should be denied, not in list
    ArgumentPatternPolicy tester_again({";","rm -rf"});
    CommandRequest sus_baka{"rm", {"-rf", "/"}, "test 9.3"};
    CommandRequest saf_n_sund{"ls",{"-l"},"test 9.4"};
    CHECK_EQ(tester_again.evaluate(sus_baka).kind, Decision::Kind::Deny);
    CHECK_EQ(tester_again.evaluate(saf_n_sund).kind, Decision::Kind::Allow);
    ConfirmPolicy tester_repeat_again({"rm", "python3"});
    CommandRequest must_ask{"rm", {}, "test 9.5"};
    CommandRequest no_ask{"ls", {}, "test9.6"};
    CHECK(tester_repeat_again.evaluate(must_ask).kind == Decision::Kind::Ask);
    CHECK(tester_repeat_again.evaluate(no_ask).kind == Decision::Kind::Allow);
    ManualClock clocked_time(25.0);
    RateLimitPolicy tester_for_lim(2,100.0, clocked_time);
    helper =tester_for_lim.evaluate(allows); //req1
    CHECK(helper.kind == Decision::Kind::Allow);
    clocked_time.advance(10.0);
    helper =tester_for_lim.evaluate(allows); //req2
    CHECK(helper.kind == Decision::Kind::Allow);
    clocked_time.advance(10.0);
    helper =tester_for_lim.evaluate(allows); // this should deny now
    CHECK(helper.kind == Decision::Kind::Deny);
}
TEST(pol_nested_chain){ //TEST 10 !!! WE ALMOST DONE FINALLYYYYYYYYYYYY
    PolicyChain inner;
    PolicyChain outer;
    inner.add(std::make_unique<AllowlistPolicy>(std::vector<std::string>{"python3"}));
    outer.add(std::make_unique<PolicyChain>(std::move(inner)));
    outer.add(std::make_unique<AllowlistPolicy>(std::vector<std::string>{"rm"}));
    CommandRequest deni{"rm",{},"test9.2"};
    auto allow_question_mark = outer.evaluate(deni);
    CHECK(allow_question_mark.kind == Decision::Kind::Deny);
}
TEST(graph_edges_and_errors){ // TEST 11!!!!!!!!
    DepGraph help_me {};
    CHECK(help_me.add_edge("a","b") == false); //no nodes exist yet
    help_me.add_node("a");
    help_me.add_node("b");
    CHECK(help_me.add_edge("a","b") == true); //first edge real to add
    CHECK(help_me.add_edge("a","b")==false);//dup edge add should fail
}
TEST(graph_dependents_order){
    DepGraph dying_inside {}; // graph constrcutor
    dying_inside.add_node("a"); // add a
    dying_inside.add_node("b");// add b
    dying_inside.add_node("c"); //add c
    dying_inside.add_edge("b","a"); // add edge from b->a
    dying_inside.add_edge("c","a");// add edge from c-> a
    auto result = dying_inside.dependents("a"); // result = dependents of node a

    CHECK(dying_inside.dependents("a") == (std::vector<std::string>{"b", "c"}));
}
//========================================================================================
// Data Benchmark Tests
//========================================================================================
TEST(heap_vs_sort_time){
    std::vector<int> numbers; //number inserter
    std::mt19937 generator(42); // random generator
    std::uniform_int_distribution<int> distribution(1, 1000000);

    for (int i = 0; i < 100000; i++) {
        numbers.push_back(distribution(generator));
    }
    std::vector<int> numbers2 = numbers;
    auto start = std::chrono::steady_clock::now();// record start time
    top_k(numbers, 10, std::less<int>{}); //top_k sorting
    auto end = std::chrono::steady_clock::now(); // record end time
    auto elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "top_k (k=10): " << elapsed << " ms\n"; // print finish time
    start = std::chrono::steady_clock::now(); // record start time
    std::sort(numbers2.begin(), numbers2.end()); // normal sort algorithm
    end = std::chrono::steady_clock::now(); // record end time
    auto sort_elapsed =std::chrono::duration<double, std::milli>(end - start).count();// total time to finish
    std::cout << "std::sort: " << sort_elapsed << " ms\n"; // print finish time
}
TEST(bst_tree_insert_height){
std::vector<std::uint64_t> to_push; //vector to initialize with numbers
std::mt19937 generator(42); //random generator
MemoryIndex linear_tree; //linear bst storage
MemoryIndex shuffled_tree;// shuffled bst storage to compare height
for(int i = 1; i<= 1000; i++){//get numbers into vector
    to_push.push_back(static_cast<std::uint64_t>(i));
}
for(auto push: to_push){//put numbers into tree from vector
    linear_tree.insert(MemoryRecord{push, std::to_string(push)});
}
std::shuffle(to_push.begin(), to_push.end(), generator);//shuffle numbers up to a 'random' order
for(auto push: to_push){//push shuffled numbers into tree
    shuffled_tree.insert(MemoryRecord{push, std::to_string(push)});
}
std::cout << "Linear Tree Height: " << linear_tree.height() << std::endl; //record height from terminal
std::cout << "Shuffled Tree Height: "<< shuffled_tree.height() << std::endl;//record height from terminal
}
TEST(index_search_time){
    std::vector<std::string> to_add = {
    "csv table numbers",
    "format table",
    "search document",
    "numbers data",
    "skill index",
    "text search",
    "table format",
    "document data",
    "csv numbers",
    "index search"
};
SkillIndex index_100,index_5000,index_1000; //3 different sized index to show scaling
std::vector<std::string> doc_100,doc_1000,doc_5000;//vector to pass into linear search
for(std::size_t i = 0; i < 100; i++){ // 100 docs
    std::string document = "document numbers csv search index skill data format table";
    index_100.add(i, document);
    doc_100.push_back(document);
}
for(std::size_t j = 0; j < 5000; j++){// 5000 docs
    std::string document = "document numbers csv search index skill data format table";
    index_5000.add(j, document);
    doc_5000.push_back(document);
}
for(std::size_t k = 0; k < 1000; k++){// 10000 docs
    std::string document = "document numbers csv search index skill data format table";
    index_1000.add(k, document);
    doc_1000.push_back(document);
}
    auto start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        index_100.search(letters,10);// 10 searchs across 100 docs
    }
    auto end = std::chrono::steady_clock::now(); // record end time
    auto elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Search (100): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
    start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        linear_search(doc_100,letters,10);// 10 searchs across 100 docs
    }
    end = std::chrono::steady_clock::now(); // record end time
    elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Linear Search(100): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
    start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        index_1000.search(letters,10);// 10 searchs across 1000 docs
    }
    end = std::chrono::steady_clock::now(); // record end time
    elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Search(1000): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
    start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        linear_search(doc_1000,letters,10);// 10 searchs across 1000 docs
    }
    end = std::chrono::steady_clock::now(); // record end time
    elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Linear Search(1000): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
    start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        index_5000.search(letters,10);// 10 searchs across 5000 docs
    }
    end = std::chrono::steady_clock::now(); // record end time
    elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Search(5000): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
    start = std::chrono::steady_clock::now();// record start time
    for(const auto& letters :to_add){
        linear_search(doc_5000,letters,10);// 10 searchs across 5000 docs
    }
    end = std::chrono::steady_clock::now(); // record end time
    elapsed = std::chrono::duration<double, std::milli>(end - start).count(); // total time to finish
    std::cout << "Linear Search(5000): " << elapsed/to_add.size() << "ms/query" <<std::endl; // print finish time
}
int main(int argc, char** argv) { return mt::run_all(argc, argv); }
