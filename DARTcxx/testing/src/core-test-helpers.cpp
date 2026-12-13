#include "core-test-helpers.hpp"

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

