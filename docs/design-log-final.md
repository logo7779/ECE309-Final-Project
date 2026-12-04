# Final Project Design Log

**Author:** Logan Maher  
**P2 code used:** Instructor reference  
**P3 code used:** Instructor reference  

**Tools used:** ChatGPT was used to help interpret compiler errors, explain data-structure behavior, and review implementation logic (my understanding of it; this also includes debugging broken code). 

**Visual Studio Code, WSL/Ubuntu, CMake, and the GNU C++ compiler were used for development and testing.

## 1. LRU Cache

The LRU cache uses a hash map and a doubly linked list. The hash map provides average-case O(1) lookup by key, while the linked list tracks usage order. The front of the list is the most recently used node, and the tail is the least recently used node.

When `get` finds a node in the middle of the list, it moves that node to the front. If the node is `X`, with previous node `P` and next node `N`, the operation reconnects the neighbors with `P->next = N` and `N->prev = P`. It then detaches `X` by setting `X->prev = nullptr`, links it before the current head with `X->next = head_` and `head_->prev = X`, and updates `head_ = X`. These are a fixed number of pointer updates, independent of the cache size.

When `put` needs to evict an entry, it removes the tail node. It saves the tail as the 'victim', moves `tail_` to `victim->prev`, and sets the new tail's `next` pointer to `nullptr`. It then removes the victim from the map and deletes it. Inserting the new node at the front also requires only a fixed number of pointer updates and one average-case O(1) map insertion. Therefore, both operations are average-case O(1).

## 2. Heap and `top_k`

The `top_k` implementation maintains a heap containing at most `k` items. Each input item is considered once. If the heap contains fewer than `k` items, the item is inserted. Otherwise, the heap's root is compared with the new item and replaced when the new item belongs in the top `k`.

Each heap insertion or removal takes O(log k), and there are `n` input items. The total time complexity is therefore O(n log k), with O(k) additional storage. This avoids sorting all `n` items, which takes O(n log n).

For a measurement using 100,000 generated integers and `k = 10`, `top_k` took approximately 8.49 ms, while sorting the full collection took approximately 63.18 ms. In this run, the heap-based approach was about 7.4 times faster. The measurement is specific to this input and environment, but it illustrates the benefit of keeping only the best `k` elements.

## 3. Binary Search Tree Height

Inserting the values 1 through 1,000 in sorted order produced a tree height of 1,000. Inserting the same values in shuffled order produced a height of 22.

The sequential insertion order creates a highly unbalanced tree because each new value is greater than the previous values. Each node is therefore added along the same side, making the tree behave like a linked list. Searching can then take O(n) time instead of the O(log n) expected from a reasonably balanced tree.

Shuffled insertion usually produces a much shorter tree because values are distributed across both sides, but it does not guarantee a balanced tree. A self-balancing structure like an AVL tree would prevent the height from growing linearly and maintain O(log n) search, insertion, and removal operations.

## 4. Three-Color DFS Cycle Detection

The graph traversal uses three colors: white for an unvisited node, gray for a node currently on the DFS path, and black for a node whose exploration is complete. An edge to a gray node indicates a cycle because that node is already an ancestor on the active traversal path. An edge to a black node does not indicate a cycle.

For example, consider the diamond-shaped dependency graph example where `a` requires both `b` and `c`, and both `b` and `c` require `d`. DFS can visit `d` through `b` and finish it, turning it black. When DFS later reaches `d` through `c`, it sees a black node. This is not a cycle; it is simply a shared dependency. A two-color visited/not-visited approach could incorrectly report a cycle in this situation because it cannot distinguish a node that is still active from one that has already been fully explored. This is why the white/grey/black scheme is necessary for a proper implementation

## 5. Skill Index Search Timing

The following measurements are the average query times from three runs. The index search is compared with the linear-search baseline.

| Documents | Index search (ms/query) | Linear search (ms/query) |
|---:|---:|---:|
| 100 | 0.389469 | 2.98965 |
| 1,000 | 1.47791 | 30.1633 |
| 5,000 | 7.444493 | 154.6897 |

As the number of documents increases, both methods take longer, but the linear search grows much more quickly. The index avoids scanning every document for every query by using the word-to-document postings lists. At 5,000 documents, the indexed search was approximately 20.8 times faster than the linear baseline. These results show the benefit of building the index once and reusing it for multiple searches.

## 6. Threat Model

The default policy chain is intended to reduce accidental or clearly unsafe command execution. The argument-pattern policy denies commands containing configured dangerous patterns, and the allowlist permits common commands such as `ls`, `cat`, `grep`, `git`, and `python3`. Commands that require confirmation are handled by the confirmation policy, while the rate limiter allows at most five requests in a 60-second window. The chain does not provide a complete security boundary: pattern matching can be bypassed or fail to recognize dangerous behavior, and an allowed command such as `python3` can still execute harmful code. Confirmation and rate limiting reduce some risks, but they do not replace operating-system-level isolation and permissions.

## 7. What I Would Change

If I were starting the project again, I would write focused tests earlier for each data structure and policy behavior. Testing edge cases as each component was implemented would have made it easier to isolate mistakes before they affected later components. I would especially test empty structures, one-element structures, boundary conditions, and cases where graph nodes or index terms are shared. This would have greatly reduced overall debugging time.
