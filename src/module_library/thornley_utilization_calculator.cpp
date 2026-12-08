#include <vector>
#include <string>
#include "../framework/module.h"                  // for direct_module and update
#include "../framework/module_helper_functions.h"  // for get_ip, get_input
#include "thornley_nutrient_dynamics.h"  // for the thornley_nutrient_dynamics namespace
#include "../framework/constants.h"                // for getting physical constants
#include "thornley_utilization_calculator.h"

using thornley_nutrient_dynamics::generate_multi_organ_quantity_names;
using thornley_nutrient_dynamics::generate_pairwise_names;
using thornley_nutrient_dynamics::get_multi_organ_ips;
using thornley_nutrient_dynamics::get_multi_organ_ops;
using thornley_nutrient_dynamics::hill_reaction_rate;
using thornley_nutrient_dynamics::senescence_logistic_fraction;
using thornley_nutrient_dynamics::organ;

thornley_utilization_calculator::thornley_utilization_calculator(
    std::vector<organ> const& organs,
    state_map const& input_quantities,
    state_map* output_quantities)
    :  // Define basic module properties by passing its name to its parent class
      direct_module(),

      // Store the organs
      organs(organs),

      // Get pointers to input quantities
      structural_carbon_ips(get_multi_organ_ips(input_quantities, organs, "structural_carbon")),
      substrate_carbon_ips(get_multi_organ_ips(input_quantities, organs, "substrate_carbon")),
      substrate_carbon_source_rate_ips(get_external_substrate_ips(input_quantities, organs)),

      // Get pointers to input parameters
      utilization_rate_constant_ips(get_multi_organ_ips(input_quantities, organs, "utilization_rate_constant")),
      utilization_km_ips(get_multi_organ_ips(input_quantities, organs, "utilization_km")),
      senescence_fraction_max_ips(get_multi_organ_ips(input_quantities, organs, "senescence_fraction_max")),
      senescence_alpha_ips(get_multi_organ_ips(input_quantities, organs, "senescence_alpha")),
      senescence_beta_ips(get_multi_organ_ips(input_quantities, organs, "senescence_beta")),
      senescence_reuse_factor_ips(get_multi_organ_ips(input_quantities, organs, "senescence_reuse_factor")),

      // Get references to input parameters
      utilization_hill_coefficient(get_input(input_quantities, "utilization_hill_coefficient")),
      Pod_start_dvi(get_input(input_quantities, "Pod_start_dvi")),
      stop_growth_dvi(get_input(input_quantities, "stop_growth_dvi")),
      DVI(get_input(input_quantities, "DVI")), // any difference from {}?

      // Get pointers to output parameters
      utilization_rate_ops(get_multi_organ_ops(output_quantities, organs, "utilization_rate")),
      structural_senescence_rate_ops(get_multi_organ_ops(output_quantities, organs, "structural_senescence_rate")),
      substrate_senescence_rate_ops(get_multi_organ_ops(output_quantities, organs, "substrate_senescence_rate")),
      substrate_carbon_source_rate_updated_ops(get_multi_organ_ops(output_quantities, organs, "substrate_carbon_source_rate_updated"))
{
}

std::vector<std::string> thornley_utilization_calculator::get_inputs(std::vector<organ> const& organs)
{
    // List the quantity names that exist for each organ
    std::vector<std::string> quantities_for_each_organ = {
        "",                                  // (Mg / ha) 
        "structural_carbon",                 // mol / m^2
        "substrate_carbon",                  // mol / m^2
        "utilization_rate_constant",         // hr^-1
        "utilization_km",                    // [10^-4 mol/Mg]
        "senescence_fraction_max",           // hr^-1
        "senescence_alpha",                  // dimensionless
        "senescence_beta",                   // [DVI]^-1
        "senescence_reuse_factor"            // dimensionless
    };

    // Append the organ names as prefixes
    std::vector<std::string> inputs = generate_multi_organ_quantity_names(organs, quantities_for_each_organ);  
    inputs.push_back("utilization_hill_coefficient");  // dimensionless
    inputs.push_back("Pod_start_dvi");
    inputs.push_back("stop_growth_dvi");
    inputs.push_back("DVI");  
    inputs.push_back("canopy_assimilation_rate");  // Mg / ha / hr
    return inputs;
}

std::vector<std::string> thornley_utilization_calculator::get_outputs(std::vector<organ> const& organs)
{
    // List the quantity names that exist for each organ
    std::vector<std::string> quantities_for_each_organ = {
        "utilization_rate",  // mol / m^2 / hr
        "structural_senescence_rate",   // mol / m^2 / hr
        "substrate_senescence_rate",   // mol / m^2 / hr
        "substrate_carbon_source_rate_updated"   // Mg / ha / hr
    };
    return generate_multi_organ_quantity_names(organs, quantities_for_each_organ);
}

void thornley_utilization_calculator::do_multi_organ_operation() const
{
    // Calculate quantities for each organ and update the relevant outputs.
    // Also add up the structural carbon values
    for (size_t i = 0; i < organs.size(); ++i) {
        // double total_C_per_m2 = *structural_carbon_ips[i] + *substrate_carbon_ips[i] ; // mol C / m^2 
        double structural_C_per_m2 = *structural_carbon_ips[i]; // mol C / m^2 
        double substrate_C_per_m2 = *substrate_carbon_ips[i]; // mol C / m^2 
        double substrate_C_concentration = *substrate_carbon_ips[i] / structural_C_per_m2;
        double structural_senescence_rate;
        double substrate_senescence_rate;
        double utilization_rate_per_m2 = structural_C_per_m2 * hill_reaction_rate(
            substrate_C_concentration, // [dimensionless]
            utilization_hill_coefficient,
            *utilization_rate_constant_ips[i],
            *utilization_km_ips[i]);  // mol / m2 / hr

        double senescence_fraction = senescence_logistic_fraction(
            DVI,
            *senescence_fraction_max_ips[i],
            *senescence_alpha_ips[i],
            *senescence_beta_ips[i]);  // mol / m2 / hr
        
        if ((organs[i].name() == "Pod" && DVI < Pod_start_dvi) || DVI > stop_growth_dvi || substrate_C_per_m2 <= 0) {
            utilization_rate_per_m2 = 0;
            senescence_fraction = 0;
        } else if (substrate_C_per_m2 <= utilization_rate_per_m2) {
            utilization_rate_per_m2 = substrate_C_per_m2;
        }

        // for organs without external carbon substrate source, 
        // or for organs with external carbon substrate source but the substrate pool is negative,
        // we set the substrate carbon source rate to 0.
        double assim_rate_updated = 0; 

        if(organs[i].has_external_carbon_substrate_source() && substrate_C_per_m2 > 0) { 
            double const cf = 0.6 / physical_constants::molar_mass_of_glucose;   // (mol C / m^2) / (Mg glucose / hr)
            double assim_rate = *substrate_carbon_source_rate_ips[i] * cf ; // mol / m^2 / hr
            assim_rate_updated = assim_rate;
            // If the substrate pool is enough to support the source rate. 
            // we need to update the source rate to be equal to the substrate pool 
            if (assim_rate < 0 && substrate_C_per_m2 <= -assim_rate) {
                assim_rate_updated = -substrate_C_per_m2;
            }
        }

        structural_senescence_rate = senescence_fraction * structural_C_per_m2;
        substrate_senescence_rate = senescence_fraction * substrate_C_per_m2 * (1 - *senescence_reuse_factor_ips[i]);

        update(utilization_rate_ops[i], utilization_rate_per_m2);
        update(structural_senescence_rate_ops[i], structural_senescence_rate);
        update(substrate_senescence_rate_ops[i], substrate_senescence_rate);
        update(substrate_carbon_source_rate_updated_ops[i], assim_rate_updated);
    }
}
