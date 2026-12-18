#include "core-test-helpers.hpp"
#include <print>

DART::ObsRecord reduce_obs_records(){
    using DistRec = upcxx::dist_object<DART::ObsRecord>;

    DART::ObsRecord my_rec{.ChangeCount = 1, .SameCount = 1};
    DistRec do_rec(my_rec);

    if(upcxx::rank_me() != 0){
        auto work = [](DistRec& r_rec, const DART::ObsRecord& rec){
            (*r_rec) += rec;
        };
        upcxx::rpc(0, work, do_rec, my_rec).wait();
    }
    upcxx::barrier();
    my_rec = (*do_rec);

    return my_rec;
}

DART::ObsRecordMM reduce_obs_records_mm(){
    using DistRecMM = upcxx::dist_object<DART::ObsRecordMM>;

    std::vector<std::uint64_t> init_v{1, 1};
    DART::ObsRecordMM my_rec{.ChangeCount = init_v, .SameCount = init_v};
    DistRecMM do_rec(my_rec);

    if(upcxx::rank_me() != 0){
        auto work = [](DistRecMM& r_rec, const DART::ObsRecordMM& rec){
            (*r_rec) += rec;
        };
        upcxx::rpc(0, work, do_rec, my_rec).wait();
    }
    upcxx::barrier();
    my_rec = (*do_rec);

    return my_rec;
}

std::expected<DeltaTable, DART::Error> test_compute_deltas(std::vector<uint32_t> &local_sources){
    DART::ExprData expr_a;
    DART::ExprData expr_b;
    DART::NodeTable Nodes{};
    auto InsertErr = Nodes.Insert("A");
    if(InsertErr.has_value()){
        return std::unexpected(InsertErr.value());
    }
    InsertErr = Nodes.Insert("B");
    if(InsertErr.has_value()){
        return std::unexpected(InsertErr.value());
    }
    InsertErr = Nodes.Insert("C");
    if(InsertErr.has_value()){
        return std::unexpected(InsertErr.value());
    }

    expr_a.push_back(std::vector<double>{1, 1, 1});
    expr_a.push_back(std::vector<double>{1, 1, 1});
    expr_a.push_back(std::vector<double>{3, 2, 7});
    expr_b.push_back(std::vector<double>{2, 2, 2});
    expr_b.push_back(std::vector<double>{3, 3, 3});
    expr_b.push_back(std::vector<double>{6, 1, 2});

    DeltaTable result = DART::ComputeDeltas(
        expr_a,
        expr_b,
        Nodes,
        local_sources,
        true
    );

    return result;
}

std::unordered_map<DART::Edge, DART::ObsRecord> test_count_observations(
    DART::AsyncMap<DART::Edge, DART::ObsRecord> &edge_obs,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> &buff_inc){
    edge_obs.Activate();
    DART::DAG prev;
    prev.insert({5, {4}});
    prev.insert({4, {2, 3}});
    prev.insert({3, {1}});
    prev.insert({2, {1}});
    prev.insert({1, {0}});
    prev.insert({0, std::unordered_set<uint32_t>{}});

    std::vector<std::string> nodes{
        "A",
        "B",
        "C",
        "D",
        "E",
        "F"
    };
    DART::LinearDomain domain(nodes.size());

    DART::ObsRecord update{
        .ChangeCount = 1,
        .SameCount = 0
    };
    for(size_t li = 0; li < domain.LocalSize; li++){
        int node_idx = domain.LocalOffset + li;
        DART::CountObservations(
            prev,
            node_idx,
            update,
            edge_obs,
            buff_inc
        );
    }
    buff_inc.FlushAll();
    buff_inc.Wait();
    upcxx::barrier();

    return edge_obs.Collapse();
}

std::unordered_map<DART::Edge, DART::ObsRecordMM> test_count_observations_mm(
    DART::AsyncMap<DART::Edge, DART::ObsRecordMM> &edge_obs_mm,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecordMM> &buff_inc_mm){
    edge_obs_mm.Activate();
    DART::DAG prev;
    prev.insert({5, {4}});
    prev.insert({4, {2, 3}});
    prev.insert({3, {1}});
    prev.insert({2, {1}});
    prev.insert({1, {0}});
    prev.insert({0, std::unordered_set<uint32_t>{}});

    std::vector<std::string> nodes{
        "A",
        "B",
        "C",
        "D",
        "E",
        "F"
    };
    DART::LinearDomain domain(nodes.size());

    DART::ObsRecordMM update{
        .ChangeCount = {1, 1},
        .SameCount = {0, 0}
    };
    for(size_t li = 0; li < domain.LocalSize; li++){
        int node_idx = domain.LocalOffset + li;
        DART::CountObservationsMM(
            prev,
            node_idx,
            update,
            edge_obs_mm,
            buff_inc_mm
        );
    }
    buff_inc_mm.FlushAll();
    buff_inc_mm.Wait();
    upcxx::barrier();

    return edge_obs_mm.Collapse();
}

std::unordered_map<uint32_t, double> test_compute_centr(){
    DART::AsyncMap<uint32_t, double> centr_map;
    centr_map.Activate();

    DART::BufferedIncrementer<uint32_t, double> buff_inc(
        centr_map,
        100
    );

    DART::Network topo{};
    topo.AddNode(0);
    topo.AddNode(1);
    topo.AddNode(2);
    topo.AddNode(3);
    topo.AddNode(4);
    topo.AddNode(5);
    topo.AddEdge(0, 1);
    topo.AddEdge(1, 2);
    topo.AddEdge(1, 3);
    topo.AddEdge(2, 4);
    topo.AddEdge(3, 4);
    topo.AddEdge(4, 5);

    std::vector<std::string> nodes{
        "A", "B", "C", "D", "E", "F"
    };
    std::sort(nodes.begin(), nodes.end());

    DART::LinearDomain domain(nodes.size());
    size_t start = domain.LocalOffset;
    size_t end   = domain.LocalOffset + domain.LocalSize;
    
    for(auto i = start; i < end; i++){
        std::unordered_map<uint32_t, int> paths_to{};
        DART::DAG dag{};
        DART::BFSCentrality(
            topo,
            i,
            paths_to,
            dag
        );
        for(auto ti = i+1; ti < nodes.size(); ti++){
            auto tgt = ti;
            DART::TravCentr(
                dag,
                tgt,
                paths_to,
                buff_inc
            );
        }
        upcxx::progress();
    }
    buff_inc.FlushAll();
    buff_inc.Wait();

    upcxx::barrier();
    for(int ri = 0; ri < upcxx::rank_n(); ri++){
        upcxx::barrier();
    }

    std::unordered_map<uint32_t, double> result = centr_map.Collapse();
    return result;
}
