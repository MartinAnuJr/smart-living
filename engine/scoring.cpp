#include "scoring.h"
#include <cmath>
#include <utility>
#include <sstream>
#include <string>
#include <string_view>
#include <iostream>
#include <set>
#include <numeric>

struct CityGroup
{
    std::string name;
    std::map<std::string, std::vector<double>> categories;
};

Scoring::Scoring(std::vector<std::string> categories) : categories_(std::move(categories))
{
}

std::vector<std::string> Scoring::validateWeights(const Weights &weights) const
{
    std::vector<std::string> errors;

    auto addError = [&](const auto &category, std::string_view message, double weight)
    {
        std::ostringstream oss;
        oss << category << ": " << message << " (got " << weight << ")";
        errors.push_back(oss.str());
    };

    for (const auto &[category, weight] : weights)
    {
        if (!std::isfinite(weight))
        {
            addError(category, "weight must be a finite number", weight);
        }
        else if (weight < 0)
        {
            addError(category, "weight must be a non-negative number", weight);
        }
    }
    return errors;
}

Scoring::Weights Scoring::applyDefaults(const Weights &user) const
{
    Weights result;
    for (const auto &category : categories_)
    {
        auto it = user.find(category);
        if (it != user.end())
        {
            result[category] = it->second;
        }
        else
        {
            result[category] = 1.0;
        }
    }
    return result;
}
std::vector<CityScore> Scoring::scoreCities(const std::vector<Fields> &rows, const Weights &weights) const
{
    std::vector<CityScore> scores;
    std::map<int, CityGroup> grouped;
    std::set<std::string> warned;

    for (const auto &row : rows)
    {
        if (row.normalized_value < 0.0 || row.normalized_value > 1.0)
        {
            if (warned.insert(row.category).second)
                std::cerr << "Normalized value out of range for city id: " << row.city_id << ", metric type id: " << row.metric_type_id << std::endl;
            continue;
        }
        else if (weights.find(row.category) == weights.end())
        {
            std::cerr << "Category not found for city id: " << row.city_id << ", metric type id: " << row.metric_type_id << std::endl;
            continue;
        }
        else
        {
            grouped[row.city_id].categories[row.category].push_back(row.normalized_value);
            grouped[row.city_id].name = row.city_name;
        }
    }

    for (const auto &[city_id, group] : grouped)
    {
        double weightedSum = 0.0, weightTotal = 0.0;
        CityScore score{city_id, group.name, 0.0, {}};

        for (const auto &[category, values] : group.categories)
        {
            double average = std::accumulate(values.begin(), values.end(), 0.0) / values.size();
            score.category_scores[category] = average;
            double w = weights.at(category);
            weightedSum += w * average;
            weightTotal += w;
        }
        if (weightTotal == 0.0)
        {
            std::cerr << "City " << group.name << ", " << city_id << " has no weighted data" << std::endl;
            continue;
        }
        score.total_score = weightedSum / weightTotal;
        scores.push_back(std::move(score));
    }
    return scores;
}
