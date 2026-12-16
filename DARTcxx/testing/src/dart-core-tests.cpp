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

DistStrVec src_nodes;
DistDeltaTable delta_tables;

DART::AsyncMap<DART::Edge, DART::ObsRecord> edge_obs;
std::unordered_map<DART::Edge, DART::ObsRecord> merged_edge_obs;

DART::AsyncMap<DART::Edge, DART::ObsRecordMM> edge_obs_mm;
std::unordered_map<DART::Edge, DART::ObsRecordMM> merged_edge_obs_mm;

std::unordered_map<std::string, double> centrality;

double TEST_EPS = 1e-8;

int main(int argc, char* argv[]){
    upcxx::init();
    src_nodes = DistStrVec(StrVec{});
    delta_tables = DistDeltaTable(DeltaTable{});
    merged_edge_obs = std::unordered_map<DART::Edge, DART::ObsRecord>{};

    //parallel work to test
    upcxx::barrier();
    reduction_rec =    reduce_obs_records();
    reduction_rec_mm = reduce_obs_records_mm();
    upcxx::barrier();

    upcxx::barrier();
    (*delta_tables) = test_compute_deltas((*src_nodes));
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
    DART::ExprMap expr_a;
    DART::ExprMap expr_b;
    //at this size the chance that any particular vector is unchanged is very low
    int size = 100;
    std::vector<double> init_v;
    for(int i = 0; i < size; i++){
        init_v.push_back(static_cast<double>(i));
    }
    expr_a["key_1"] = init_v;
    expr_a["key_2"] = init_v;
    expr_b["key_1"] = init_v;
    expr_b["key_2"] = init_v;
    DART::PermuteExpr(expr_a, expr_b, rand);
    REQUIRE(!std::ranges::equal(expr_a.at("key_1"), init_v));
    REQUIRE(!std::ranges::equal(expr_a.at("key_2"), init_v));
    REQUIRE(!std::ranges::equal(expr_b.at("key_1"), init_v));
    REQUIRE(!std::ranges::equal(expr_b.at("key_2"), init_v));

    auto init_sum  = std::ranges::fold_left(init_v,             0.0, std::plus{});
    auto key_1_sum = std::ranges::fold_left(expr_a.at("key_1"), 0.0, std::plus{});
    key_1_sum     += std::ranges::fold_left(expr_b.at("key_1"), 0.0, std::plus{});
    auto key_2_sum = std::ranges::fold_left(expr_a.at("key_2"), 0.0, std::plus{});
    key_2_sum     += std::ranges::fold_left(expr_b.at("key_2"), 0.0, std::plus{});
    init_sum      *= 2.0;

    REQUIRE_THAT(key_1_sum,
            Catch::Matchers::WithinAbs(init_sum, TEST_EPS));
    REQUIRE_THAT(key_2_sum,
            Catch::Matchers::WithinAbs(init_sum, TEST_EPS));
}

TEST_CASE("PermuteExpr throws correct exceptions", "[PermuteExpr]"){
    RNG rand{1};
    DART::ExprMap expr_a;
    DART::ExprMap expr_b;
    int size = 4;
    std::vector<double> init_v;
    for(int i = 0; i < size; i++){
        init_v.push_back(static_cast<double>(i));
    }
    expr_a["key_1"] = init_v;
    expr_a["key_2"] = init_v;
    expr_b["key_3"] = init_v;
    expr_b["key_4"] = init_v;
    REQUIRE_THROWS_AS(
        DART::PermuteExpr(expr_a, expr_b, rand),
        std::runtime_error
    );
}

TEST_CASE("deltas are computed correctly", "[ComputeDeltas]"){
    using rank_type = upcxx::intrank_t;
    std::unordered_map<rank_type, StrVec> rank_to_src_nodes;
    DeltaTable merged_deltas{};

    for(rank_type ri = 0; ri < upcxx::rank_n(); ri++){
        auto work = [](const DistStrVec& r_src_nodes) -> StrVec {
            return *r_src_nodes;
        };
        StrVec remote_src_nodes = upcxx::rpc(ri, work, src_nodes).wait();
        for(const auto& src_node : remote_src_nodes){
            rank_to_src_nodes.insert({ri, remote_src_nodes});
        }
    }

    StrVec remote_src_nodes{};
    for(const auto& [ri, src_nodes] : rank_to_src_nodes){
        for(const auto& src_node : src_nodes){
            remote_src_nodes.push_back(src_node);
        }
    }
    StrVec expected_nodes{"A", "B", "C"};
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
    REQUIRE(merged_deltas.contains({"A", "B"}));
    REQUIRE(merged_deltas.contains({"A", "C"}));
    REQUIRE(merged_deltas.contains({"B", "C"}));
    REQUIRE_THAT(
        merged_deltas.at({"A", "B"}),
        Catch::Matchers::WithinAbs(
            1.0,
            TEST_EPS
        )
    );
    REQUIRE_THAT(
        merged_deltas.at({"A", "C"}),
        Catch::Matchers::WithinAbs(
            2.0,
            TEST_EPS
        )
    );
    REQUIRE_THAT(
        merged_deltas.at({"B", "C"}),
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
    DART::DAG prev = BFS(topo, "A");
    REQUIRE(prev.at("F").size() == 1);
    REQUIRE(prev.at("F").contains("E"));

    REQUIRE(prev.at("E").size() == 2);
    REQUIRE(prev.at("E").contains("D"));
    REQUIRE(prev.at("E").contains("C"));

    REQUIRE(prev.at("C").size() == 1);
    REQUIRE(prev.at("C").contains("B"));

    REQUIRE(prev.at("D").size() == 1);
    REQUIRE(prev.at("D").contains("B"));

    REQUIRE(prev.at("B").size() == 1);
    REQUIRE(prev.at("B").contains("A"));

    REQUIRE(prev.at("A").size() == 0);
}

TEST_CASE("CountObservations produces correct results", "[CountObservations]"){
    REQUIRE(merged_edge_obs.at({"A", "B"}) == DART::ObsRecord{5, 0});
    REQUIRE(merged_edge_obs.at({"B", "C"}) == DART::ObsRecord{3, 0});
    REQUIRE(merged_edge_obs.at({"B", "D"}) == DART::ObsRecord{3, 0});
    REQUIRE(merged_edge_obs.at({"D", "E"}) == DART::ObsRecord{2, 0});
    REQUIRE(merged_edge_obs.at({"C", "E"}) == DART::ObsRecord{2, 0});
    REQUIRE(merged_edge_obs.at({"E", "F"}) == DART::ObsRecord{1, 0});
}

TEST_CASE("CountObservationsMM produces correct results", "[CountObservationsMM]"){
    REQUIRE(merged_edge_obs_mm.at({"A", "B"}) == DART::ObsRecordMM{{5, 5}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({"B", "C"}) == DART::ObsRecordMM{{3, 3}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({"B", "D"}) == DART::ObsRecordMM{{3, 3}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({"D", "E"}) == DART::ObsRecordMM{{2, 2}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({"C", "E"}) == DART::ObsRecordMM{{2, 2}, {0, 0}});
    REQUIRE(merged_edge_obs_mm.at({"E", "F"}) == DART::ObsRecordMM{{1, 1}, {0, 0}});
}

TEST_CASE("BFSCentrality counts paths correctly", "[BFSCentrality]"){
    DART::Network topo{};
    /*
     *           C -- 
     * A -- B -<      > -- E -- F
     *           D --
     */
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
    std::unordered_map<std::string, int> paths_to{};
    DART::DAG dag{};
    DART::BFSCentrality(
        topo,
        "A",
        paths_to,
        dag
    );
    REQUIRE(paths_to.at("A") == 1);
    REQUIRE(paths_to.at("B") == 1);
    REQUIRE(paths_to.at("C") == 1);
    REQUIRE(paths_to.at("D") == 1);
    REQUIRE(paths_to.at("E") == 2);
    REQUIRE(paths_to.at("F") == 2);
}

TEST_CASE("TravCentr produces the correct centrality", "[TravCentr]"){
//{'A': 5.0, 'B': 9.5, 'C': 7.0, 'D': 7.0, 'E': 9.5, 'F': 5.0}
    REQUIRE_THAT(
        centrality.at("A"),
        Catch::Matchers::WithinAbs(5.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at("B"),
        Catch::Matchers::WithinAbs(9.5, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at("C"),
        Catch::Matchers::WithinAbs(7.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at("D"),
        Catch::Matchers::WithinAbs(7.0, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at("E"),
        Catch::Matchers::WithinAbs(9.5, TEST_EPS)
    );
    REQUIRE_THAT(
        centrality.at("F"),
        Catch::Matchers::WithinAbs(5.0, TEST_EPS)
    );
}

TEST_CASE("NodeTable behaves correctly", "[NodeTable]"){
    DART::NodeTable NTable{};
    std::vector<std::string> Nodes{"A", "B", "C", "D", "E"};
    std::expected<bool, DART::NtError> InsertOk;
    for(const auto& NodeName : Nodes){
        InsertOk = NTable.Insert(NodeName);
        REQUIRE(InsertOk.has_value());
    }

    SECTION("inserting duplicates results in the expected error"){
        InsertOk = NTable.Insert("A");
        REQUIRE(!InsertOk.has_value());
        REQUIRE(InsertOk.error() == DART::NtError::DUPLICATE);
    }

    SECTION("state is correct before lock"){
        auto Names = NTable.ViewNodeNames();
        REQUIRE(Names.size() == Nodes.size());
        auto LookupIdOk   = NTable.LookupById(0);
        auto LookupNameOk = NTable.LookupByName("A");
        REQUIRE(!LookupIdOk.has_value());
        REQUIRE(LookupIdOk.error() == DART::NtError::UNLOCKED);
        REQUIRE(!LookupNameOk.has_value());
        REQUIRE(LookupNameOk.error() == DART::NtError::UNLOCKED);
    }

    SECTION("state is correct after lock"){
        //can lock and is now sorted
        auto LockOk = NTable.Lock();
        REQUIRE(LockOk.has_value());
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
        REQUIRE(LookupNameOk.error() == DART::NtError::MISSING);
        REQUIRE(!LookupIdOk.has_value());
        REQUIRE(LookupIdOk.error() == DART::NtError::MISSING);

        //cant insert after lock
        InsertOk = NTable.Insert("F");
        REQUIRE(!InsertOk.has_value());
        REQUIRE(InsertOk.error() == DART::NtError::LOCKED);

        // cant relock
        LockOk = NTable.Lock();
        REQUIRE(!LockOk.has_value());
        REQUIRE(LockOk.error() == DART::NtError::LOCKED);

    }
}
