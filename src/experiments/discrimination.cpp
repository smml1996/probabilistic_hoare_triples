
#include "experiments.hpp"
#include "reset.cpp"

class ZPDiscr : public ResetProblem {
protected:
    void set_hidden_index_to() override {
        this->set_hidden_index = true;
    }
    void set_global_equality() override {
        QuantumState::use_global_eq = false;
    }
public:
    void set_min_max_horizon(const MethodType &method) override {
        this->min_horizon = 1;
        this->max_horizon = 6;
    }

    ZPDiscr(const string &name, const set<QuantumHardware>& hw_list) : ResetProblem(name, hw_list) {
        this->setup_params();
    };


    vector<pair<shared_ptr<HybridState>, double>> get_initial_distribution(const unordered_map<int, int> &embedding) const override {
        assert (embedding.size() == 1);
        vector<pair<shared_ptr<HybridState>, double>> result;

        auto classical_state = make_shared<ClassicalState>();
        auto state0 = make_shared<QuantumState>(vector<int>({embedding.at(0)}), this->precision);
        result.push_back(make_pair(make_shared<HybridState>(state0, classical_state), 0.5));

        auto H0 = Instruction(GateName::H, embedding.at(0));
        auto state1 = state0->apply_instruction(H0);

        result.push_back(make_pair(make_shared<HybridState>(state1, classical_state), 0.5));

        return result;
    }

    [[nodiscard]] bool guard(const shared_ptr<POMDPVertex>& vertex, const unordered_map<int, int>& embedding, const shared_ptr<POMDPAction>& action) const override {
        if (*action == HALT_ACTION) return false;
        if (vertex->hybrid_state->classical_state->read(1)) {
            return false;
        }
        return true;
    }

    vector<shared_ptr<POMDPAction>> get_actions(HardwareSpecification &hardware_spec, const unordered_map<int, int> &embedding) const override {
        assert(embedding.size() == 1);
        assert(embedding.find(0) != embedding.end());


        vector<Instruction> H_seq = hardware_spec.to_basis_gates_impl(Instruction(GateName::H,
            embedding.at(0)));
        // H_seq.emplace_back(GateName::Write1, 2);
        auto H0 = make_shared<POMDPAction>("H0", H_seq, this->precision, vector<Instruction>({Instruction(GateName::H, 0)}));

        auto P0 = make_shared<POMDPAction>("P0",
            vector<Instruction>({Instruction(GateName::Meas, embedding.at(0), 0),
                // Instruction(GateName::Write1, 3)
                }),
            this->precision,
            vector<Instruction>({Instruction(GateName::Meas, 0, 0)}));

        auto determine0 = make_shared<POMDPAction>("Is0",
            vector<Instruction>({Instruction(GateName::Write0, 0), Instruction(GateName::Write1, 1)}),
            this->precision,
            vector<Instruction>({Instruction(GateName::Write0, 0)}));

        auto determinePlus = make_shared<POMDPAction>("IsPlus",
            vector<Instruction>({Instruction(GateName::Write1, 0), Instruction(GateName::Write1, 1)}),
            this->precision,
            vector<Instruction>({Instruction(GateName::Write1, 0)}));
        return {H0, P0, determine0, determinePlus};
    }

    MyFloat postcondition(const Belief &belief, const unordered_map<int, int> &embedding) override {
        assert (embedding.size() == 1);
        auto state0 = QuantumState({embedding.at(0)}, this->precision);
        auto H = Instruction(GateName::H, embedding.at(0));
        auto state1 = state0.apply_instruction(H);
        MyFloat result("0", this->precision*(this->max_horizon+1));
        for (auto it : belief.probs) {
            assert(it.first->hidden_index == 0 || it.first->hidden_index == 1);
            auto hybrid_state = it.first->hybrid_state;
            auto cs = hybrid_state->classical_state;
            if (cs->read(0) == it.first->hidden_index) {
                result = result + it.second;
            }
        }
        return result;
    }

    shared_ptr<Algorithm> get_textbook_algorithm(MethodType &method, const int &horizon) override {
        auto hardware_spec = HardwareSpecification(QuantumHardware::PerfectHardware, false, false);
        auto action_mappings = this->get_actions_dictionary(hardware_spec, 1);
        if (horizon == 1 || horizon == 2) {
            auto new_head = make_shared<Algorithm>(make_shared<POMDPAction>(random_branch), 0, 5, -1); // we are not going to use precision
            new_head->children.push_back(make_shared<Algorithm>(action_mappings["P0"], 0, 10, -1));
            new_head->children.push_back(normalize_algorithm(make_shared<Algorithm>(action_mappings["IsPlus"], 0, 10, -1)));
            new_head->children_probs.insert({0, 2.0/3.0});
            new_head->children_probs.insert({1, 1.0/3.0});
            auto meas_node = new_head->children.at(0);
            new_head->children[0] = normalize_algorithm(meas_node);
            return new_head;
        }
        auto new_head = make_shared<Algorithm>(make_shared<POMDPAction>(random_branch), 0, 5, -1); // we are not going to use precision
        new_head->children_probs.insert({0, 0.5});
        new_head->children_probs.insert({1, 0.5});

        // simple measurements
        shared_ptr<Algorithm> on1 = make_shared<Algorithm>(make_shared<POMDPAction>(HALT_ACTION), 1, 10, 1);
        shared_ptr<Algorithm> on0 = make_shared<Algorithm>(make_shared<POMDPAction>(HALT_ACTION), 0, 10, 1);
        auto simple_meas_sequence = this->build_meas_sequence(horizon, 0, action_mappings["P0"], make_shared<ClassicalState>(), on0, on1);
        new_head->children.push_back(normalize_algorithm(simple_meas_sequence));

        // -------------
        // apply h0 and then measurement sequences
        auto h0_node = make_shared<Algorithm>(action_mappings["H0"], 1, 10, -1);
        shared_ptr<Algorithm> onH1 = make_shared<Algorithm>(action_mappings["Is0"], 1, 10, -1);
        shared_ptr<Algorithm> onH0 = make_shared<Algorithm>(action_mappings["IsPlus"], 0, 10, -1);
        auto other_meas_node = this->build_meas_sequence(horizon-2, 0, action_mappings["P0"], make_shared<ClassicalState>(), onH0, onH1);
        h0_node->children.push_back(other_meas_node);

        new_head->children.push_back(normalize_algorithm(h0_node));

        return new_head;
    }
};