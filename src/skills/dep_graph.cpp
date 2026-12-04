// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"
#include <algorithm> //need for std::find()
#include <stack>//dfs stack
#include <utility>//dfs stack indexing
#include <map>//node color map
#include <queue>//bfs dependents
bool DepGraph::add_node(const std::string& name) {
    // TODO
    if(requires_.find(name)!= requires_.end()){
        return false; //dont add it into the list bc it already exists
    }
    std::vector<std::string> name_new,name_requires;
    requires_[name] = name_new;//create new key with empty vector
    required_by_[name] = name_requires;//create new key with empty vector
    return true; //name added as a key
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    // TODO
    if(requires_.find(from) == requires_.end()){//from doesnt exist
        return false;
    }
    if(std::find(requires_[from].begin(), requires_[from].end(), to) != requires_[from].end()){
        return false; //already in list
    }
    requires_[from].push_back(to);//add in order
    required_by_[to].push_back(from);//add in order
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    // TODO
    if(requires_.find(name) == requires_.end()){ //doesnt exist in map
        return false;
    }
    return true; //else exists in map
}

std::size_t DepGraph::node_count() const noexcept {
    // TODO
    return requires_.size(); //directly return # of elements in graph
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    // TODO: return the stored list; for an unknown name return a reference
    // to an empty vector that outlives the call (e.g. a function-local
    // static const).
    
    static const std::vector<std::string> kNone;
    if(!has_node(name)){
        return kNone;
    }
    auto it = requires_.find(name);
    return it->second;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // TODO: DFS with three colors (white / gray = on the current path /
    // black = finished). Spec §6.2 gives the exact error strings, and
    // Appendix D traces the diamond.
    // Clues:
    //  * Keep a vector<string> path of the gray nodes: push_back when a node
    //    turns gray, pop_back when it turns black. When an edge reaches a
    //    gray node x, the cycle is the part of path from x to the end, then
    //    x again. Check yourself with a>b, a>c, c>a: the answer is
    //    "cycle: a -> c -> a" (b is already finished and must not appear).
    //  * Append a node to *out when it turns BLACK (after its requirements),
    //    never when it turns gray.
    //  * Order of checks for each edge: missing node, then gray (cycle),
    //    then white (visit). Black: skip, that is not a cycle.
    //  * Separators are exactly " -> " (space, dash, greater-than, space).
    (*out).clear();
    (*error).clear();
    if(!has_node(root)){
        *error = "unknown: "+ root;
        return false;
    }
    enum class Color {White, Gray, Black};
    std::map<std::string, Color> node_colors;
    for(const auto& node :requires_){
        node_colors[node.first] = Color::White; //initialize all nodes to white to start
    }
    std::vector<std::string> path; //empty vector to push/pop traversal path onto/out of
    std::stack<std::pair<std::string, std::size_t>> stack;
    node_colors[root] = Color::Gray; //first one to visit
    path.push_back(root); //add to path
    stack.push({root,0}); //add to stack
    while(!stack.empty()){ //begin iteration
        auto current_node = stack.top(); //pull top of stack
        auto current_req = requirements(current_node.first); //pull current reqs
        if(current_node.second < current_req.size()){ //while reqs still are not done
            std::string next_node = current_req[current_node.second]; //pull next required node
            stack.top().second++; //increment index so we get ordering correct on pop
            if(!has_node(next_node)){
            *error = "missing: " + next_node + " (required by "+ current_node.first +")";
            return false;
            }
            if(node_colors[next_node] == Color::Gray){
                auto cycle_start_node = std::find(path.begin(), path.end(), next_node);//iterator to start of cycle
                *error = "cycle: ";
                for(auto it = cycle_start_node; it != path.end(); ++it){
                    *error += *it;
                    *error += " -> ";
                }
                *error += next_node;
                return false;
            }
            else if(node_colors[next_node] == Color::White){
                node_colors[next_node] = Color::Gray; //change color to gray
                path.push_back(next_node); //add to path
                stack.push({next_node, 0}); //push it to the stack to go through its dependencies
            }
            else{
                continue; //black operation. do nothing with it
            }
        }
        else{
            node_colors[current_node.first] = Color::Black; //done with node, change it to black
            path.pop_back(); //remove current bc we are done with it
            out->push_back(current_node.first);// add node to search order
            stack.pop(); //remove from the stack
        }
        
    }
    return true;
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    // TODO: BFS over the reversed edges.
    // Clues:
    //  * Mark `name` itself as seen before you start, so a cycle can't add
    //    it to the result.
    //  * The order is by (distance, name). Easiest: sort each BFS level
    //    alphabetically before appending it. Sorting the whole result by
    //    name alone loses the nearest-first order.
    //  * std::queue<std::pair<std::string, int>> (node, distance) works, or
    //    process one level (a vector) at a time.
    if(!has_node(name)){
        return {};
    }
    std::queue<std::string> queue; //used for the BFS search
    std::map<std::string, bool> visits; //map of visits with true or false
    std::vector<std::string> dependents,next_dependents;
    for(const auto& node :required_by_){ //from dfs initialization
        visits[node.first] = false; //initialize all nodes as unvisited
    }
    queue.push(name);
    visits[name] = true;
    auto find = required_by_.find(name);
    auto next_requirements = find->second;
    while(!queue.empty()){
        next_dependents.clear();
        auto sizing = queue.size();  
        for(std::size_t i=0; i<sizing ; i++){//traverse entire requirement vector
            std::string current_visit = queue.front();
            queue.pop();
            find = required_by_.find(current_visit);
            next_requirements = find->second;
            for(std::size_t k = 0; k< next_requirements.size(); k++){
                if(!visits[next_requirements[k]]){ // has it been visited already?
                    next_dependents.push_back(next_requirements[k]); //
                    visits[next_requirements[k]] = true; //set true before addign to queue
                }
            }
        }
        std::sort(next_dependents.begin(), next_dependents.end());
        for(std::size_t k=0;k<next_dependents.size();k++){
            dependents.push_back(next_dependents[k]);
            queue.push(next_dependents[k]);
        }
    }
    return dependents;
}
