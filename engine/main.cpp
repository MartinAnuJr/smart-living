#include "db.h"
#include "scoring.h"
#include <iostream>
#include <map>
#include <string>

int main()
{
    Database db("../data/smart_living.db");
    std::vector<Fields> rows = db.pullData();
    Scoring scoring({"economy", "education", "housing"});
    Scoring::Weights testWeights = {
        {"economy", .7},
        {"education", .9},
        {"housing", .2}};

    for (const auto &error : scoring.validateWeights(testWeights))
    {
        std::cout << error << std::endl;
    }
    // std::cout << "Ending validation" << std::endl << std::endl;
    Scoring::Weights x = scoring.applyDefaults(testWeights);

    std::vector<CityScore> scores = scoring.scoreCities(rows, x);
    for (const auto &city : scores)
    {
        std::cout << city.city_name << std::endl;
        for (const auto &[category, value] : city.category_scores)
        {
            std::cout << category << ": " << value << std::endl;
        }

        std::cout << "Total score: " << city.total_score << std::endl
                  << std::endl;
    }

    if (db.writeScores(scores)) {
        std::cout << "writeScores successful" << std::endl;
    } else {
        std::cout << "writeScores failed" << std::endl;
    }
    return 0;
}