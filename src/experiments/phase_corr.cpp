//
// Created by smuroyal on 30.12.26.
//
//
// Created by smuroyal on 30.09.26.
//

#ifndef PHASECORR_H
#define PHASECORR_H
#include <cassert>

#include "bitflip.cpp"
using namespace std;

class PhaseCorrect : public Experiment {
protected:
    void set_num_batches() override {
        this->num_batches = 20;
    }

    void set_num_vars() override {
        this->nqvars = 2;
        this->ncvars = 1;
    }

    void set_hidden_index_to() override {
        this->set_hidden_index = false;
    }

    void set_methods() override {
        this->method_types.clear();
        // this->method_types.insert(MethodType::SingleDistBellman);
        this->method_types.insert(MethodType::Convex);
    }

    void set_global_equality() override {
        QuantumState::use_global_eq = false;
    }

    void set_uses_cnot() override {
        this->uses_cnot = false;
    }
    void set_min_max_horizon(const MethodType &method) override {
        this->min_horizon = 2;
        if (method == MethodType::SingleDistBellman) {
            this->max_horizon = 7;
        } else {
            this->max_horizon = 7;
        }
    }

public:
    PhaseCorrect(const string &name, const set<QuantumHardware> &hw_list) : Experiment(name, hw_list) {
        this->setup_params();
    };

    vector<pair<shared_ptr<HybridState>, double> >
    get_initial_distribution(const unordered_map<int, int> &embedding) const override {
        auto classical_state = make_shared<ClassicalState>();
        auto state0 = make_shared<QuantumState>(vector<int>({embedding.at(0)}), this->precision);

        assert(embedding.size() == 2);
        vector<pair<shared_ptr<HybridState>, double> > result;

        auto X0 = Instruction(GateName::X, embedding.at(0));
        auto X1 = Instruction(GateName::X, embedding.at(0));
        auto Z0 = Instruction(GateName::H, embedding.at(0));
        for (int hidden_index = 0; hidden_index < 4; hidden_index++) {
            auto state = make_shared<QuantumState>(vector<int>({embedding.at(0)}), this->precision);

            if (hidden_index == 1 || hidden_index == 3) {
                state = state->apply_instruction(X0);
            }

            if (hidden_index == 2 || hidden_index == 3) {
                state = state->apply_instruction(X1);
                state = state->apply_instruction(Z0);
            }
            result.emplace_back(new HybridState(state, classical_state), 0.25);
        }

        return result;
    }

    MyFloat postcondition(const Belief &belief, const unordered_map<int, int> &embedding) override {
        MyFloat answer("0", this->precision * (this->max_horizon + 1));

        for (const auto &it: belief.probs) {
            auto qs = it.first->hybrid_state->quantum_state;
            auto is_target = this->target_vertices.find(it.first->id);
            if (is_target != this->target_vertices.end()) {
                if (is_target->second) {
                    answer = answer + it.second;
                }
            } else {
                auto state = make_shared<QuantumState>(vector<int>({embedding.at(0)}), this->precision);
                bool found = false;
                auto X0 = Instruction(GateName::X, embedding.at(0));
                auto X1 = Instruction(GateName::X, embedding.at(0));
                for (int hidden_index = 0; hidden_index < 4 && !found; hidden_index++) {
                    auto target_state = make_shared<QuantumState>(vector<int>({embedding.at(0)}), this->precision);
                    if (hidden_index == 1 || hidden_index == 3) {
                        target_state = target_state->apply_instruction(X0);
                    }

                    if (hidden_index == 2 || hidden_index == 3) {
                        target_state = target_state->apply_instruction(X1);
                    }
                    if (*qs == *target_state) {
                        answer = answer + it.second;
                        this->target_vertices[it.first->id] = true;
                        found = true;
                    }
                }

                if (!found) {
                    this->target_vertices[it.first->id] = false;
                }
            }
        }

        return answer;
    }

    vector<shared_ptr<POMDPAction> > get_actions(HardwareSpecification &hardware_spec,
                                                 const unordered_map<int, int> &embedding) const override {
        assert(embedding.size() == 2);

        vector<shared_ptr<POMDPAction> > result;

        auto Z_seq = hardware_spec.to_basis_gates_impl(Instruction(GateName::Z,
                                                     embedding.at(0)));
        const auto Z0 = make_shared<POMDPAction>("Z0", Z_seq, this->precision, vector<Instruction>({
                                                     Instruction(GateName::Z, 0)
                                                 }));
        result.push_back(Z0);

        auto seqH0 = hardware_spec.to_basis_gates_impl(Instruction(GateName::H, embedding.at(0)));
        auto H0 = make_shared<POMDPAction>("H0", seqH0, this->precision, vector<Instruction>({
                                               Instruction(GateName::H, 0)
                                           }));
        result.push_back(H0);

        auto CX_seq = hardware_spec.to_basis_gates_impl(Instruction(GateName::Cnot,
                                                     vector<int>({embedding.at(0)}), embedding.at(1)));
        const auto CX01 = make_shared<POMDPAction>("CX01", CX_seq, this->precision, vector<Instruction>({
                                                     Instruction(GateName::Cnot, vector<int>({0}), 1)
                                                 }));
        result.push_back(CX01);



        auto P1 = make_shared<POMDPAction>("P1",
                                           vector<Instruction>({Instruction(GateName::Meas, embedding.at(1), 0)}),
                                           this->precision,
                                           vector<Instruction>({Instruction(GateName::Meas, 1, 0)}));
        result.push_back(P1);

        return result;
    }

    [[nodiscard]] vector<unordered_map<int, int> > get_hardware_scenarios(
        HardwareSpecification const &hardware_spec) const override {
        vector<unordered_map<int, int> > result;
        vector<int> pivot_qubits;
        if (hardware_spec.get_hardware() != QuantumHardware::PerfectHardware && hardware_spec.num_qubits < 14) {
            unordered_map<int, int> d_temp;
            d_temp[0] = 0;
            d_temp[1] = 1;
            return {d_temp};
        } else {
            for (auto q: get_meas_pivot_qubits(hardware_spec, 1)) {
                pivot_qubits.push_back(q);
            }
        }

        for (int q1_index = 0; q1_index < pivot_qubits.size(); q1_index++) {
            vector<pair<int, double> > couplers = hardware_spec.get_sorted_qubit_couplers(q1_index);
            if (couplers.size() > 0) {
                {
                    unordered_map<int, int> d_temp;// most noisy pair of couplers for this target
                    d_temp[0] = couplers[0].first;
                    d_temp[1] = pivot_qubits[q1_index];
                    result.push_back(d_temp);
                }

                if (couplers.size() > 1)
                {
                    unordered_map<int, int> d_temp;// least noisy pair of couplers for this target
                    d_temp[0] = couplers[couplers.size() - 1].first;
                    d_temp[1] = pivot_qubits[q1_index];
                    result.push_back(d_temp);
                }
            }

        }

        return result;
    }


    shared_ptr<Algorithm> get_textbook_algorithm(MethodType &method, const int &horizon) override {
        auto hardware_spec = HardwareSpecification(QuantumHardware::PerfectHardware, false, false);
        auto action_mappings = this->get_actions_dictionary(hardware_spec, this->nqvars);
        shared_ptr<Algorithm> head_dummy = make_shared<Algorithm>(action_mappings["Z0"], 0, this->precision, 1);
        shared_ptr<Algorithm> on1 = make_shared<Algorithm>(action_mappings["Z0"], 1, this->precision, 1);
        shared_ptr<Algorithm> on0 = make_shared<Algorithm>(make_shared<POMDPAction>(HALT_ACTION), 0, this->precision, 1);
        head_dummy->children.push_back(this->build_meas_sequence(horizon-1, 0, action_mappings["P1"],
                                                         make_shared<ClassicalState>(), on0, on1));

        assert (head_dummy->children.size() == 1);
        auto head = head_dummy->children[0];
        return normalize_algorithm(head);
    }
};

#endif
