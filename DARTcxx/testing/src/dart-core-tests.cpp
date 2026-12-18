#include <algorithm>
#include <print>
#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <upcxx/upcxx.hpp>

#include "algorithm.hpp"
#include "rng.hpp"
#include "core-test-helpers.hpp"

DART::ObsRecord   reduction_rec;
DART::ObsRecordMM reduction_rec_mm;

DistNodeVec src_nodes;
DistDeltaTable delta_tables;

DART::AsyncMap<DART::Edge, DART::ObsRecord> edge_obs;
std::unordered_map<DART::Edge, DART::ObsRecord> merged_edge_obs;

DART::AsyncMap<DART::Edge, DART::ObsRecordMM> edge_obs_mm;
std::unordered_map<DART::Edge, DART::ObsRecordMM> merged_edge_obs_mm;

std::unordered_map<uint32_t, double> centrality;

double TEST_EPS = 1e-8;

void Die(DART::Error Err){
    std::string tag = "[UNKNOWN]";
    switch (Err.EType) {
        case DART::ErrorType::DATA:
            tag = "[DATA]";
            break;
        case DART::ErrorType::NODETABLE:
            tag = "[NODETABLE]";
            break;
        default:
            break;
    }
    std::println(stderr, "exiting due to {} error", tag);
    std::exit(1);
}

int main(int argc, char* argv[]){
    upcxx::init();
    src_nodes = DistNodeVec(NodeVec{});
    delta_tables = DistDeltaTable(DeltaTable{});
    merged_edge_obs = std::unordered_map<DART::Edge, DART::ObsRecord>{};

    //parallel work to test
    upcxx::barrier();
    reduction_rec =    reduce_obs_records();
    reduction_rec_mm = reduce_obs_records_mm();
    upcxx::barrier();

    upcxx::barrier();
    auto DeltasOk = test_compute_deltas((*src_nodes));
    if(!DeltasOk.has_value()){
        Die(DeltasOk.error());
    }
    (*delta_tables) = DeltasOk.value();
    upcxx::barrier();

    upcxx::barrier();
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> buff_inc(edge_obs, 100);
    merged_edge_obs = test_count_observations(edge_obs, buff_inc);
    upcxx::barrier();

    upcxx::barrier();
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecordMM> buff_inc_mm(edge_obs_mm, 100);
    merged_edge_obs_mm = test_count_observations_mm(edge_obs_mm, buff_inc_mm);
    upcxx::barrier();

    upcxx::barrier();
    centrality = test_compute_centr();
    upcxx::barrier();

    //handle the catch2 session on the root rank
    upcxx::barrier();
    int result = 0;
    if(upcxx::rank_me() == 0){
        result = Catch::Session().run(argc, argv);
    }

    //cleanup upcxx
    upcxx::barrier();
    upcxx::finalize();
    return result;
}

TEST_CASE("ObsRecords function as expected",
          "[ObsRecord]") {
    DART::ObsRecord rec{};
    DART::ObsRecord another_rec{.ChangeCount = 2, .SameCount = 3};
    DART::ObsRecord yet_another_rec{.ChangeCount = 2, .SameCount = 3};
    REQUIRE(rec.ChangeCount == 0);
    REQUIRE(rec.SameCount   == 0);
    SECTION("adding two ObsRecords produces correct results"){
        rec += another_rec;
        REQUIRE(rec.ChangeCount == 2);
        REQUIRE(rec.SameCount   == 3);
        rec += another_rec;
        REQUIRE(rec.ChangeCount == 4);
        REQUIRE(rec.SameCount   == 6);
    }
    SECTION("can compare two ObsRecords"){
        REQUIRE(rec != yet_another_rec);
        REQUIRE(rec != another_rec);
        REQUIRE(another_rec == yet_another_rec);
    }
}

TEST_CASE("ObsRecordsMM function as expected",
          "[ObsRecordMM]") {
    DART::ObsRecordMM rec{
        .ChangeCount = {0, 0},
        .SameCount = {0, 0}
    };
    DART::ObsRecordMM another_rec{
        .ChangeCount = {2, 2},
        .SameCount = {3, 3}
    };
    DART::ObsRecordMM yet_another_rec{
        .ChangeCount = {2, 2},
        .SameCount = {3, 3}
    };
    std::vector<uint64_t> test_v{0, 0};
    REQUIRE(std::ranges::equal(rec.ChangeCount, test_v));
    REQUIRE(std::ranges::equal(rec.SameCount,   test_v));
    SECTION("adding two ObsRecordMMs produces correct results"){
        rec += another_rec;
        test_v[0] = 2;
        test_v[1] = 2;
        REQUIRE(std::ranges::equal(rec.ChangeCount, test_v));
        test_v[0] = 3;
        test_v[1] = 3;
        REQUIRE(std::ranges::equal(rec.SameCount,   test_v));
        rec += another_rec;
        test_v[0] = 4;
        test_v[1] = 4;
        REQUIRE(std::ranges::equal(rec.ChangeCount, test_v));
        test_v[0] = 6;
        test_v[1] = 6;
        REQUIRE(std::ranges::equal(rec.SameCount,   test_v));
    }
    SECTION("can compare two ObsRecordMMs"){
        REQUIRE(rec != yet_another_rec);
        REQUIRE(rec != another_rec);
        REQUIRE(another_rec == yet_another_rec);
    }
}

TEST_CASE("ObsRecords can be distributed over the comm network", "[Distributed ObsRecord]"){
    REQUIRE(reduction_rec.ChangeCount == upcxx::rank_n());
    REQUIRE(reduction_rec.SameCount   == upcxx::rank_n());
}

TEST_CASE("ObsRecordMMs can be distributed over the comm network",
          "[Distributed ObsRecordMM]"){
    REQUIRE(reduction_rec_mm.ChangeCount[0] == upcxx::rank_n());
    REQUIRE(reduction_rec_mm.ChangeCount[1] == upcxx::rank_n());
    REQUIRE(reduction_rec_mm.SameCount[0]   == upcxx::rank_n());
    REQUIRE(reduction_rec_mm.SameCount[1]   == upcxx::rank_n());
}

TEST_CASE("PermuteExpr effectively permutes data", "[PermuteExpr]"){
    RNG rand{1};
    DART::ExprData expr_a;
    DART::ExprData expr_b;
    //at this size the chance that any particular vector is unchanged is very low
    int size = 100;
    std::vector<double> init_v;
    for(int i = 0; i < size; i++){
        init_v.push_back(static_cast<double>(i));
    }
    expr_a.push_back(init_v);
    expr_a.push_back(init_v);
    expr_b.push_back(init_v);
    expr_b.push_back(init_v);
    DART::PermuteExpr(expr_a, expr_b, rand);
    REQUIRE(!std::ranges::equal(expr_a[0], init_v));
    REQUIRE(!std::ranges::equal(expr_a[1], init_v));
    REQUIRE(!std::ranges::equal(expr_b[0], init_v));
    REQUIRE(!std::ranges::equal(expr_b[1], init_v));

    auto init_sum  = std::ranges::fold_left(init_v,    0.0, std::plus{});
    auto key_1_sum = std::ranges::fold_left(expr_a[0], 0.0, std::plus{});
    key_1_sum     += std::ranges::fold_left(expr_b[0], 0.0, std::plus{});
    auto key_2_sum = std::ranges::fold_left(expr_a[1], 0.0, std::plus{});
    key_2_sum     += std::ranges::fold_left(expr_b[1], 0.0, std::plus{});
    init_sum      *= 2.0;

    REQUIRE_THAT(key_1_sum,
            Catch::Matchers::WithinAbs(init_sum, TEST_EPS));
    REQUIRE_THAT(key_2_sum,
            Catch::Matchers::WithinAbs(init_sum, TEST_EPS));
}

TEST_CASE("PermuteExpr throws correct exceptions", "[PermuteExpr]"){
    RNG rand{1};
    DART::ExprData expr_a;
    DART::ExprData expr_b;
    int size = 4;
    std::vector<double> init_v;
    for(int i = 0; i < size; i++){
        init_v.push_back(static_cast<double>(i));
    }
    expr_a.push_back(init_v);
    expr_a.push_back(init_v);
    expr_b.push_back(init_v);
    expr_b.push_back(init_v);
    REQUIRE_THROWS_AS(
        DART::PermuteExpr(expr_a, expr_b, rand),
        std::runtime_error
    );
}

TEST_CASE("deltas are computed correctly", "[ComputeDeltas]"){
    using rank_type = upcxx::intrank_t;
    using NodeIdVec = std::vector<uint32_t>;
    std::unordered_map<rank_type, NodeIdVec> rank_to_src_nodes;
    DeltaTable merged_deltas{};

    for(rank_type ri = 0; ri < upcxx::rank_n(); ri++){
        auto work = [](const DistNodeVec& r_src_nodes) -> NodeVec {
            return *r_src_nodes;
        };
        NodeVec remote_src_nodes = upcxx::rpc(ri, work, src_nodes).wait();
        for(const auto& src_node : remote_src_nodes){
            rank_to_src_nodes.insert({ri, remote_src_nodes});
        }
    }

    NodeVec remote_src_nodes{};
    for(const auto& [ri, src_nodes] : rank_to_src_nodes){
        for(const auto& src_node : src_nodes){
            remote_src_nodes.push_back(src_node);
        }
    }
    NodeVec expected_nodes{0, 1, 2};
    REQUIRE(std::ranges::equal(remote_src_nodes, expected_nodes));

    for(rank_type ri = 0; ri < upcxx::rank_n(); ri++){
        auto work = [](const DistDeltaTable& r_dtables) -> DeltaTable {
            return *r_dtables;
        };
        DeltaTable r_dtables = upcxx::rpc(ri, work, delta_tables).wait();
        for(const auto& [edge_name, delta] : r_dtables){
            merged_deltas.insert({edge_name, delta});
        }
    }
    REQUIRE(merged_deltas.contains({0, 1}));
    REQUIRE(merged_deltas.contains({0, 2}));
    REQUIRE(merged_deltas.contains({1, 2}));
    REQUIRE_THAT(
        merged_deltas.at({0, 1}),
        Catch::Matchers::WithinAbs(
            1.0,
            TEST_EPS
        )
    );
    REQUIRE_THAT(
        merged_deltas.at({0, 2}),
        Catch::Matchers::WithinAbs(
            2.0,
            TEST_EPS
        )
    );
    REQUIRE_THAT(
        merged_deltas.at({1, 2}),
        Catch::Matchers::WithinAbs(
            3.0,
            TEST_EPS
        )
    );
}

TEST_CASE("BFS finds the correct DAG", "[BFS]"){
    DART::Network topo{};
    /*
     *           C -- 
     * A -- B -<      > -- E -- F
     *           D --
     */
    /*
     *           2 -- 
     * 0 -- 1 -<      > -- 4 -- 5
     *           3 --
     */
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
    DART::DAG prev = BFS(topo, 0);
    REQUIRE(prev.at(5).size() == 1);
    REQUIRE(prev.at(5).contains(4));

    REQUIRE(prev.at(4).size() == 2);
    REQUIRE(prev.at(4).contains(3));
    REQUIRE(prev.at(4).contains(2));

    REQUIRE(prev.at(2).size() == 1);
    REQUIRE(prev.at(2).contains(1));

    REQUIRE(prev.at(3).size() == 1);
    REQUIRE(prev.at(3).contains(1));

    REQUIRE(prev.at(1).size() == 1);
    REQUIRE(prev.at(1).contains(0));

    REQUIRE(prev.at(0).size() == 0);
}

TEST_CASE("CountObservations produces correct results", "[CountObservations]"){
    REQUIRE(merged_edge_obs.at({0, 1}) == DART::ObsRecord{5, 0});
    REQUIRE(merged_edge_obs.at({1, 2}) == DART::ObsRecord{3, 0});
    REQUIRE(merged_edge_obs.at({1, 3}) == DART::ObsRecord{3, 0});
    REQUIRE(merged_edge_obs.at({3, 4}) == DART::ObsRecord{2, 0});
    REQUIRE(merged_edge_obs.at({2, 4}) == DART::ObsRecord{2, 0});
    REQUIRE(merged_edge_obs.at({4, 5}) == DART::ObsRecord{1, 0});
}

TEST_CASE("CountObservationsMM produces correct results", "[CountObservationsMM]"){
    REQUIRE(merged_edge_obs_mm.at({0, 1}) == DART::ObsRecordMM{{5, 5}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({1, 2}) == DART::ObsRecordMM{{3, 3}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({1, 3}) == DART::ObsRecordMM{{3, 3}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({3, 4}) == DART::ObsRecordMM{{2, 2}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({2, 4}) == DART::ObsRecordMM{{2, 2}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({4, 5}) == DART::ObsRecordMM{{1, 1}, {0, 0}});
}

TEST_CASE("BFSCentrality counts paths correctly", "[BFSCentrality]"){
    DART::Network topo{};
    /*
     *           C -- 
     * A -- B -<      > -- E -- F
     *           D --
     */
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
    std::unordered_map<uint32_t, int> paths_to{};
    DART::DAG dag{};
    DART::BFSCentrality(
        topo,
        0,
        paths_to,
        dag
    );
    REQUIRE(paths_to.at(0) == 1);
    REQUIRE(paths_to.at(1) == 1);
    REQUIRE(paths_to.at(2) == 1);
    REQUIRE(paths_to.at(3) == 1);
    REQUIRE(paths_to.at(4) == 2);
    REQUIRE(paths_to.at(5) == 2);
}

TEST_CASE("TravCentr produces the correct centrality", "[TravCentr]"){
//{'A': 5.0, 'B': 9.5, 'C': 7.0, 'D': 7.0, 'E': 9.5, 'F': 5.0}
    REQUIRE_THAT(
        centrality.at(0),
        Catch::Matchers::WithinAbs(5.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at(1),
        Catch::Matchers::WithinAbs(9.5, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at(2),
        Catch::Matchers::WithinAbs(7.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at(3),
        Catch::Matchers::WithinAbs(7.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at(4),
        Catch::Matchers::WithinAbs(9.5, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at(5),
        Catch::Matchers::WithinAbs(5.0, TEST_EPS)
    );
}

TEST_CASE("NodeTable behaves correctly", "[NodeTable]"){
    DART::NodeTable NTable{};
    std::vector<std::string> Nodes{"A", "B", "C", "D", "E"};
    std::optional<DART::Error> InsertErr;
    for(const auto& NodeName : Nodes){
        InsertErr = NTable.Insert(NodeName);
        REQUIRE(!InsertErr.has_value());
    }

    SECTION("inserting duplicates results in the expected error"){
        InsertErr = NTable.Insert("A");
        REQUIRE(InsertErr.has_value());
        REQUIRE(InsertErr.value().EType == DART::ErrorType::NODETABLE);
    }

    SECTION("state is correct before lock"){
        auto Names = NTable.ViewNodeNames();
        REQUIRE(Names.size() == Nodes.size());
        auto LookupIdOk   = NTable.LookupById(0);
        auto LookupNameOk = NTable.LookupByName("A");
        REQUIRE(!LookupIdOk.has_value());
        REQUIRE(LookupIdOk.error().EType == DART::ErrorType::NODETABLE);
        REQUIRE(!LookupNameOk.has_value());
        REQUIRE(LookupNameOk.error().EType == DART::ErrorType::NODETABLE);
    }

    SECTION("state is correct after lock"){
        //can lock and is now sorted
        auto LockOk = NTable.Lock();
        REQUIRE(!LockOk.has_value());
        auto Names = NTable.ViewNodeNames();
        REQUIRE(Names.size() == Nodes.size());
        REQUIRE(std::ranges::is_sorted(Names));

        //can look up all the nodes by Name
        uint32_t Idx = 0;
        for(const auto& Name : Nodes){
            auto LookupNameOk = NTable.LookupByName(Name);
            REQUIRE(LookupNameOk.has_value());
            REQUIRE(LookupNameOk.value() == Idx);
            Idx++;
        }

        //can look up all the nodes by ID
        for(uint32_t i = 0; i < Nodes.size(); i++){
            auto LookupIdOk = NTable.LookupById(i);
            REQUIRE(LookupIdOk.has_value());
            REQUIRE(LookupIdOk.value() == Nodes[i]);
        }

        //missing nodes by name or id
        auto LookupNameOk = NTable.LookupByName("F");
        auto LookupIdOk   = NTable.LookupById(5);
        REQUIRE(!LookupNameOk.has_value());
        REQUIRE(LookupNameOk.error().EType == DART::ErrorType::NODETABLE);
        REQUIRE(!LookupIdOk.has_value());
        REQUIRE(LookupIdOk.error().EType == DART::ErrorType::NODETABLE);

        //cant insert after lock
        auto InsertErr = NTable.Insert("F");
        REQUIRE(InsertErr.has_value());
        REQUIRE(InsertErr.value().EType == DART::ErrorType::NODETABLE);

        // cant relock
        auto LockErr = NTable.Lock();
        REQUIRE(LockErr.has_value());
        REQUIRE(LockErr.value().EType == DART::ErrorType::NODETABLE);

    }
}
