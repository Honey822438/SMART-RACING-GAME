# Test coverage map (PDF §9.1)

Run: `./build/racing_tests` (all) or `./build/racing_tests <substring>` (filter).
Framework: plain assert-style runner in `tests/` (no external library). Every case prints PASS/FAIL.
Total: **139 tests**, all passing (Release and ASan/UBSan builds).

| §9.1 area | Required case | Test(s) |
|---|---|---|
| Graph | single vertex | `graph_single_vertex`, `bfs_single_vertex_source_equals_target` |
| | disconnected | `bfs_unreachable_disconnected`, `dfs_connected_components`, `kruskal_disconnected_gives_forest` |
| | cyclic | `bfs_cyclic_graph_terminates`, `dfs_cycle_cases`, `dfs_cycle_matches_oracles_on_random_graphs` |
| | branching | `graph_branching_three_way_junction`, `enumerate_routes_diamond_and_limits` |
| | dead end | `dfs_dead_end_analysis`, `dfs_dead_end_ignores_mandatory_vertices` |
| | directed / undirected | `graph_directed_listed_one_way`, `graph_undirected_listed_both_ways`, `bfs_respects_direction` |
| Routing | source = target | `route_source_equals_target`, `bfs_single_vertex_source_equals_target` |
| | unreachable target | `route_unreachable_and_invalid`, `plan_infeasible_when_leg_cut` |
| | blocked edge | `route_blocked_edge_excluded`, `bfs_blocked_edge_reroutes` |
| | equal-cost paths | `route_equal_cost_paths_deterministic` |
| | zero-weight edges | `route_zero_weight_edges`, `cost_zero_weights_give_zero_cost` |
| | graph changes during race | `plan_recalculates_after_closure_mid_race`, `plan_recalculates_after_cost_change`, `race_road_closure_mid_race_reroutes_without_restart` |
| | optimality | `route_dijkstra_equals_astar_equals_bruteforce`, `route_dijkstra_equals_astar_all_pairs_on_circuits`, `bfs_pdf_example_min_edges_not_min_distance` |
| Resources | insufficient fuel | `refuel_insufficient_fuel_no_station_infeasible`, `race_out_of_fuel_is_dnf` |
| | full tank | `refuel_full_tank_enough_no_stop` |
| | unavailable station | `refuel_unavailable_station_infeasible`, `planner_all_stations_off_is_infeasible` |
| | capacity limit | `refuel_capacity_limit_infeasible`, `refuel_max_purchase_forces_two_stops`, `planner_purchase_capped_by_tank_space` |
| | zero-cost pickup | `planner_zero_cost_pickup_on_route_selected`, `knapsack_edge_cases` |
| | infeasible plan | `planner_low_fuel_unreachable_station_infeasible`, `refuel_invalid_inputs` |
| | DP vs greedy | `knapsack_pdf_example_greedy_30_dp_48`, `knapsack_team_case1/2_greedy_strictly_worse`, `knapsack_dp_matches_bruteforce_random`, `refuel_dp_matches_bruteforce_random` |
| Events | simultaneous events | `events_simultaneous_applied_together` |
| | deterministic ties | `events_order_time_priority_sequence`, `events_random_order_matches_sorted_oracle` |
| | cancellation | `events_lazy_cancellation`, `events_cancel_before_firing_no_effect` |
| | expiration | `events_expiry_restores_state`, `events_nitro_booster_collect_and_expire` |
| | missing targets | `events_missing_or_invalid_targets_rejected`, `graph_invalid_targets_rejected` |
| | overlapping effects | `events_overlapping_effects_same_edge`, `events_overlapping_closures_and_shortcut_toggle`, `events_fuel_station_toggle_overlap`, `graph_overlapping_effects_recomputed` |
| Sorting | empty / singleton | `sort_empty_and_single`, `topk_edge_cases` |
| | random, sorted, reverse | `sort_random_sorted_reverse`, `quicksort_large_sorted_reverse_and_all_equal` |
| | duplicate-heavy | `sort_duplicate_heavy`, `heapsort_and_mergesort_large_random_with_duplicates`, `heap_duplicates_and_empty_after_pops` |
| | same comparator / id tie-break | `championship_tiebreak_chain`, `sort_needs_id_tiebreak`, `mergesort_is_stable` |
| Integration | complete race | `race_full_races_all_circuits_complete`, `race_is_deterministic` |
| | multiple laps, ordered checkpoints | `race_checkpoints_in_order_and_multi_lap`, `plan_never_skips_checkpoint_even_if_shorter` |
| | DNF | `race_out_of_fuel_is_dnf`, `race_permanent_closure_gives_dnf_ranked_by_progress` |
| | road closure | `race_road_closure_mid_race_reroutes_without_restart`, `race_wait_then_continue_when_road_reopens` |
| | championship standings | `integration_full_championship_standings`, `championship_accumulates_races` |

## Bugs found by tests (for the report, §7)
- M2: dead-end definition and route-enumeration `truncated` flag.
- M4: test-helper crash, over-capacity rounding in refuelling, one-station-per-race limit.
- M5: route enumeration work bound, generator bridge test (`||` vs `&&`).
- M6: purchase after replanning at a station, nitro fuel replanning, station-detour placement.
- **M9: quick sort with a plain median-of-three pivot used ~480·n comparisons on 200 000 sorted
  items (≈ n^1.5 growth): the Dijkstra 3-way partition scrambles the "greater" part into a pattern
  that defeats median-of-three. Fixed with Tukey's ninther for ranges > 40 → ~27·n (n log n).**
