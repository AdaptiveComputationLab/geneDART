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

DeltaTable test_compute_deltas(std::vector<std::string> &local_sources){

    DART::ExprMap expr_a;
    DART::ExprMap expr_b;
    std::vector<std::string> node_vector{"A", "B", "C"};

    expr_a["A"] = std::vector<double>{1, 1, 1};
    expr_a["B"] = std::vector<double>{1, 1, 1};
    expr_a["C"] = std::vector<double>{3, 2, 7};
    expr_b["A"] = std::vector<double>{2, 2, 2};
    expr_b["B"] = std::vector<double>{3, 3, 3};
    expr_b["C"] = std::vector<double>{6, 1, 2};

    DeltaTable result = DART::ComputeDeltas(
        expr_a,
        expr_b,
        node_vector,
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
    prev.insert({"F", {"E"}});
    prev.insert({"E", {"C", "D"}});
    prev.insert({"D", {"B"}});
    prev.insert({"C", {"B"}});
    prev.insert({"B", {"A"}});
    prev.insert({"A", {}});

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
            nodes[node_idx],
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
    prev.insert({"F", {"E"}});
    prev.insert({"E", {"C", "D"}});
    prev.insert({"D", {"B"}});
    prev.insert({"C", {"B"}});
    prev.insert({"B", {"A"}});
    prev.insert({"A", {}});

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
            nodes[node_idx],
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

std::unordered_map<std::string, double> test_compute_centr(){
    DART::AsyncMap<std::string, double> centr_map;
    centr_map.Activate();

    DART::BufferedIncrementer<std::string, double> buff_inc(
        centr_map,
        100
    );

    DART::Network topo{};
    topo.AddNode("A");
    topo.AddNode("B");
    topo.AddNode("C");
    topo.AddNode("D");
    topo.AddNode("E");
    topo.AddNode("F");
    topo.AddEdge("A", "B");
    topo.AddEdge("B", "C");
    topo.AddEdge("B", "D");
    topo.AddEdge("C", "E");
    topo.AddEdge("D", "E");
    topo.AddEdge("E", "F");

    std::vector<std::string> nodes{
        "A", "B", "C", "D", "E", "F"
    };
    std::sort(nodes.begin(), nodes.end());

    DART::LinearDomain domain(nodes.size());
    size_t start = domain.LocalOffset;
    size_t end   = domain.LocalOffset + domain.LocalSize;
    
    for(auto i = start; i < end; i++){
        std::unordered_map<std::string, int> paths_to{};
        DART::DAG dag{};
        DART::BFSCentrality(
            topo,
            nodes[i],
            paths_to,
            dag
        );
        for(auto ti = i+1; ti < nodes.size(); ti++){
            auto tgt = nodes[ti];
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

    std::unordered_map<std::string, double> result = centr_map.Collapse();
    return result;
}
