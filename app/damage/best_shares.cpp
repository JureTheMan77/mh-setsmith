#include "best_shares.h"

#include <cstddef>
#include <optional>
#include <stdexcept>

namespace user_data {
    namespace {
        constexpr double tiny = 1e-9;

        // The simplex method: one row for each limit, the last column is what is left of it. Behind the choices stands what each limit does not use.
        class shares_table {
        private:
            std::vector<std::vector<double>> rows;
            std::vector<double> worth; // what one more of a column adds
            std::vector<std::size_t> chosen; // the column of each row

            // the first one, so it never goes round in a circle
            [[nodiscard]] std::optional<std::size_t> worth_adding() const {
                for (std::size_t column = 0; column < worth.size(); column++) {
                    if (worth.at(column) > tiny) {
                        return column;
                    }
                }
                return std::nullopt;
            }

            // the row that runs out first
            [[nodiscard]] std::size_t tightest(const std::size_t column) const {
                std::optional<std::size_t> best;
                double least = 0;
                for (std::size_t row = 0; row < rows.size(); row++) {
                    if (const double cost = rows.at(row).at(column); cost > tiny) {
                        const double most = rows.at(row).back() / cost;
                        if (!best || most < least || (most == least && chosen.at(row) < chosen.at(*best))) {
                            best = row;
                            least = most;
                        }
                    }
                }
                if (!best) {
                    throw std::invalid_argument("a choice without a limit");
                }
                return *best;
            }

            void enter(const std::size_t row, const std::size_t column) {
                const double pivot = rows.at(row).at(column);
                for (double& one : rows.at(row)) {
                    one /= pivot;
                }
                for (std::size_t other = 0; other < rows.size(); other++) {
                    if (const double times = rows.at(other).at(column); other != row && times != 0) {
                        for (std::size_t at = 0; at < rows.at(other).size(); at++) {
                            rows.at(other).at(at) -= times * rows.at(row).at(at);
                        }
                    }
                }
                const double times = worth.at(column);
                for (std::size_t at = 0; at < worth.size(); at++) {
                    worth.at(at) -= times * rows.at(row).at(at);
                }
                chosen.at(row) = column;
            }

        public:
            shares_table(const std::vector<double>& gains, const std::vector<std::vector<double>>& costs, const std::vector<double>& limits) : worth(gains) {
                worth.resize(gains.size() + limits.size());
                for (std::size_t row = 0; row < limits.size(); row++) {
                    std::vector<double> one = costs.at(row);
                    one.resize(worth.size() + 1);
                    one.at(gains.size() + row) = 1;
                    one.back() = limits.at(row);
                    rows.push_back(std::move(one));
                    chosen.push_back(gains.size() + row);
                }
            }

            void solve() {
                for (std::optional<std::size_t> column = worth_adding(); column; column = worth_adding()) {
                    enter(tightest(*column), *column);
                }
            }

            [[nodiscard]] std::vector<double> get_shares(const std::size_t count) const {
                std::vector<double> out(count);
                for (std::size_t row = 0; row < rows.size(); row++) {
                    if (chosen.at(row) < count) {
                        out.at(chosen.at(row)) = rows.at(row).back();
                    }
                }
                return out;
            }
        };
    }

    std::vector<double> best_shares(const std::vector<double>& gains, const std::vector<std::vector<double>>& costs, const std::vector<double>& limits) {
        shares_table table(gains, costs, limits);
        table.solve();
        return table.get_shares(gains.size());
    }
} // user_data
