#include "db.h"
#include "scoring.h"
#include <iostream>
#include <map>
#include <string>


int main() {
    Database db("../data/smart_living.db");
    std::vector<Fields> rows = db.pullData();
    Scoring scoring({"economy", "education", "housing"});
    Scoring::Weights testWeights = {
        {"economy", .7},
        {"education", .4},
        {"housing", .9}
    };
    scoring.applyDefaults(testWeights);
    for (const auto& error: scoring.validateWeights(testWeights)) {
        std::cout << error << std::endl;
    }

    std::cout << "Ending validation" << std::endl;
    std::vector<CityScore> scores = scoring.scoreCities(rows, testWeights);

    for (const auto& city : scores) {
        std::cout << city.city_name << std::endl;
        for (const auto& [category, value] : city.category_scores) {
            std::cout << category << ": " << value << std::endl;
        }
        std::cout << "Total score: " << city.total_score << std::endl;
    }
    return 0;
}