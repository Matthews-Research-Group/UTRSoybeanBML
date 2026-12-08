## Overview

The Thornley utilization-transport-resistance (UTR) model represents the flow of
carbon between plant tissues and its use for growth. Descriptions of several
variations of this model can be found in [Thornley 1972], [Thornley 1998], and
[Thornley 2011].

This repository contains a collection of modules that implement a version of the
UTR model that includes respiration and senescence, but does not (currently)
consider nitrogen. The model is adapted from Thornley's original formulation so
that it can run dynamically at an hourly time step within the Soybean-BioCro
framework ([Matthews 2022]; [Lochocki 2022]) and represent reproductive
development. In the soybean model, the plant consists of four organs (leaf,
stem, root, and pod), connected by three transport links (leaf to stem, stem to
root, and stem to pod). See details below.

## Types of carbon

The following are descriptions of the types of carbon included in the model:

> Here a two-state variable model (structure and substrate; Warren Wilson, 1967)
> is described. 'Substrate' includes storage (easily remobilizable) components.
>
> ([Thornley 2011])

> The experimental scientist will wish to know where this substrate is and how
> it might be measured. In the present model it is envisaged that in each part
> of the plant there is _effectively_ a single pool of substrate which is
> readily available for the purposes of utilization or transport. It is possible
> that a measurement of the sugar concentratration in the sap might provide an
> initially adequate measure of substrate concentration, although in the longer
> term these quantities need to be more precisely defined.
>
> ([Thornley 1972])

> Plant dry matter is considered to consist of structure (X) and of substrates
> (carbon (C) and nitrogen (N)).
>
> ([Thornley 1998])

Note that although the model can include nitrogen, our implementation only
includes carbon. Also note that while Thornley provides several definitions for
substrate carbon, the structural carbon is not usually explicitly defined.
However, it is safe to assume from the definitions above that the structural
carbon must include any components that are not easily remobilizable, such as
carbon incorporated into cell walls or other such components.

Thornley also notes that carbon is not the only component of structural plant
material; for example, he writes that "We assumed that 40% of total dry mass is
structural C" ([Thornley 2011]). Thus, in our model we also distinguish between
structural carbon and biomass.

In this document, we use the following symbols to refer to these different types
of carbon, where the subscript $O$ denotes the organ (leaf, stem, root, or pod):
- $C_{sub, O}$ is the substrate carbon per unit ground area (mol m⁻²);
  Thornley's $S$
- $C_{str, O}$ is the structural carbon per unit ground area (mol m⁻²);
  Thornley's $X$
- $M_O$ is the dry biomass (Mg ha⁻¹)

In this implementation, the biomass is proportional to the sum of the
structural and substrate carbon, $M_O \propto C_{str, O} + C_{sub, O}$ (see
[Biomass](#biomass)), rather than to the structural carbon alone.

## Processes

The major processes included in Thornley's model are utilization and transport.
However, other processes are also sometimes included, such as senescence (or
litter formation) and respiration. Of course, it is also necessary to consider
photosynthesis as the source of substrate carbon in the leaf. Each of these
processes applies to different types of carbon or to different tissue
components.

> There are only two significant types of process in the plant: transport, and
> chemical/biochemical conversion. Both are necessary and sufficient to
> accomplish allocation. Allocation is the outcome of the processes of substrate
> supply, transport and utilization.
>
> ([Thornley 1998])

> Substrate either remains in the pool of substrate, or it is used for the
> construction of new plant material... The consumption of substrate for growth
> depends upon the local substrate concentration, and obeys a simple relation
> which is widely applied in biochemistry to enzyme-dependent reactions.
>
> ([Thornley 1972])

> Structural dry matter is produced by growth and lost to litter.
>
> ([Thornley 1998])

> It will be assumed that the rate of transport of substrate can be described by
> an expression of the form (`rate of transport of substrate`) =
> (`concentration difference`) / (`a resistance`). Thus, the substrate flows
> down the concentration gradient at a rate proportional to the gradient.
>
> ([Thornley 1972])

To summarize:
- Substrate carbon is subject to transport and utilization.
- Utilization refers to the biochemical conversion of substrate carbon into
  structural carbon.
- Of the utilized substrate carbon, most contributes to the growth of structural
  carbon but some is lost to growth respiration.
- Substrate carbon is transported among plant components, where the transport
  is driven by concentration gradients between the components.
- Structural carbon increases through utilization and decreases through
  senescence.
- Senescence removes a fraction of the organ. All of the structural carbon in
  the senesced part becomes litter. Part of its substrate carbon is retained in
  the organ's substrate pool and the rest becomes litter.
- Photosynthesis is a source of substrate carbon (in the leaf), and utilization
  is a sink of substrate carbon.

Because carbon allocation between organs emerges from the local utilization and
transport rates, it is not prescribed (unlike in a partitioning model) and
changes in response to factors that affect source, sink, or transport
relationships.

## Equations

### Substrate concentrations

The equations for the utilization and transport rates depend on the
concentrations of substrate carbon in each plant tissue compartment. In
principle, the substrate carbon concentration in an organ is the substrate
carbon divided by the volume of the compartment. The volume is not generally
known, but instead is expected to be proportional to the mass of structural
carbon:

> Assuming that the volume of the reaction in which substrate utilization takes
> place is proportional to the mass of structural C
>
> ([Thornley 2011])

Thus, we use the mass fraction $MF_O$ (dimensionless), the ratio of substrate
carbon to structural carbon, as a proxy for the substrate concentration:

$$
MF_O = \frac{C_{sub, O}}{C_{str, O}}
$$

If densities are similar across plant tissue compartments, then differences in
the mass fractions should be similar to differences in the true substrate
concentrations.

**Note**: Because the biomass is proportional to $C_{str, O} + C_{sub, O}$
rather than to $C_{str, O}$, the ratio $C_{sub, O} / M_O$ is not an equivalent
measure of substrate concentration.

### Utilization

Thornley used Michaelis-Menten kinetics for the utilization rate,
$r_{u, O} = V_O \, k_O S_O / (K_O + S_O)$, where $V_O$ is the organ volume
([Thornley 1972]). We replace it with a Hill equation. Glucose utilization
begins with phosphorylation by hexokinase, the rate-limiting enzyme of the first
step of glycolysis, which exhibits cooperative substrate binding
([Matschinsky 1996]). The resulting sigmoidal response, which the
Michaelis-Menten equation cannot capture, produces near-zero utilization at low
substrate carbon and a sharper transition into saturation at high substrate
carbon. The utilization rate $r_{u, O}$ (mol m⁻² hr⁻¹) is

$$
r_{u, O} = C_{str, O} \cdot \frac{v_{\max, O}}{1 + \left( \frac{K_O}{MF_O} \right)^{h}}
$$

where the structural carbon $C_{str, O}$ replaces the organ volume,
$v_{\max, O}$ is the maximum utilization rate (hr⁻¹), $K_O$ is the mass
fraction at which the utilization rate is half of its maximum (dimensionless),
and $h$ is the Hill coefficient. We set $h = 2$, within the experimentally
reported range of 1.4 to 2.3 for hexokinase ([Matschinsky 1996];
Ureta 1976; [Van Schaftingen 2013]).

As in Thornley's model, a fixed fraction $k_{res, O}$ of the utilized substrate
carbon is lost to growth respiration, and the remainder becomes structural
carbon:

$$
r_{res, O} = k_{res, O} \cdot r_{u, O}
$$

$$
r_{grow, O} = (1 - k_{res, O}) \cdot r_{u, O}
$$

### Transport

Thornley described transport as the substrate concentration difference divided
by a resistance $R_{ij}$, scaled by the total plant volume $V$:
$r_{trans, O_i \to O_j} = V (S_{O_i} - S_{O_j}) / R_{ij}$ ([Thornley 1972]).
In our model, the transport rate (mol m⁻² hr⁻¹) is the mass fraction
gradient multiplied by the conductance between the two organs:

$$
r_{trans, O_i \to O_j} = SF_{O_i \to O_j} \cdot \sigma_{O_i \to O_j} \cdot \left( MF_{O_i} - MF_{O_j} \right)
$$

where $O_i$ and $O_j$ are two connected organs, $\sigma_{O_i \to O_j}$ (hr⁻¹)
is the substrate conductance between them, and $SF_{O_i \to O_j}$ (mol m⁻²)
is a scaling factor that accounts for the increase in conductance as the organs
grow. A positive rate moves substrate from $O_i$ to $O_j$.

Scaling by the total plant volume becomes unrealistic when a new organ begins
growing partway through the simulation: a pod with near-zero mass would receive
an influx scaled by the whole-plant volume that far exceeds what the pod can
utilize. The substrate concentration would then become larger in the pod than in
the stem, reversing the gradient and exporting carbon from the pod. Instead, we
scale the conductance by the structural carbon of the smaller of the two organs:

$$
SF_{O_i \to O_j} = \min\left( C_{str, O_i}, C_{str, O_j} \right)^{\gamma}
$$

where $\gamma$ adjusts for the allometric relationship between conductance and
structural carbon. For simplicity, we set $\gamma = 1$.

### Senescence

The senescence fraction $f_{sene, O}$ (hr⁻¹) of the leaf, stem, and root is a
logistic function of the development index (DVI):

$$
f_{sene, O} = \frac{v_{sene, \max, O}}{1 + e^{\alpha_O (\beta_O - DVI)}}
$$

where $v_{sene, \max, O}$ (hr⁻¹) is the maximum senescence rate, $\alpha_O$
controls how fast the senescence rate increases with DVI, and $\beta_O$ is the
DVI at which the senescence rate reaches half of its maximum.

All of the structural carbon in the senesced part of the organ becomes litter:

$$
r_{litter, str, O} = f_{sene, O} \cdot C_{str, O}
$$

A fraction $f_r$ of the substrate carbon in the senesced part of the organ is
retained in the organ's substrate pool, and the rest becomes litter:

$$
r_{retain, O} = f_r \cdot f_{sene, O} \cdot C_{sub, O}
$$

$$
r_{litter, sub, O} = (1 - f_r) \cdot f_{sene, O} \cdot C_{sub, O}
$$

The retained substrate carbon is treated the same as the rest of the organ's
substrate carbon, so it is available for utilization or transport, rather than
being remobilized to other organs immediately as in the partitioning model
([Matthews 2022]). The total rate of litter production is

$$
r_{litter, O} = r_{litter, str, O} + r_{litter, sub, O}
$$

### Overall rates of change of substrate and structural carbon

The rate of change of the substrate carbon (mol m⁻² hr⁻¹) is determined by
the carbon influx and efflux:

$$
\frac{dC_{sub, O_i}}{dt} = -r_{u, O_i} - r_{litter, sub, O_i} - r_{trans, O_i \to O_j} + r_{trans, O_k \to O_i}
$$

where $O_j$ are the organs that receive substrate from $O_i$ and $O_k$ are the
organs that supply substrate to $O_i$. In the leaf, the net canopy assimilation
rate $A_{net}$ is also included as an influx.

The rate of change of the structural carbon (mol m⁻² hr⁻¹) is determined by
growth and senescence:

$$
\frac{dC_{str, O}}{dt} = r_{grow, O} - r_{litter, str, O}
$$

### Biomass

The dry biomass of each organ, $M_O$ (Mg ha⁻¹), is the sum of its substrate
and structural carbon multiplied by a conversion factor $f$:

$$
M_O = f \cdot \left( C_{sub, O} + C_{str, O} \right)
$$

Assuming that most of the crop consists of carbohydrates (CH₂O), we use
$f = 0.3$ Mg dry mass ha⁻¹ per mol C m⁻².

### Development stage control

Thornley's model represented only vegetative growth. We extend it to
reproductive development by adding a pod organ. The development index
accumulates at a rate determined by thermal time and photoperiod, using the
same phenology models as the original Soybean-BioCro ([Matthews 2022]):

- Pod utilization and transport into the pod are activated only after the DVI
  exceeds $DVI_{pod\ start}$, which corresponds to the onset of stage R3
  (beginning pod).
- All utilization and transport processes cease once the crop reaches
  physiological maturity, defined by $DVI_{stop\ growth}$.

Both thresholds are free parameters that are estimated together with the other
model parameters.

## Implementation

### Quantity names

The symbols above correspond to the following quantities in this package, where
`Organ` is `Leaf`, `Stem`, `Root`, or `Pod`, and `A_to_B` is a transport link
(`Leaf_to_Stem`, `Stem_to_Root`, or `Stem_to_Pod`):

| Symbol | Quantity | Units |
| --- | --- | --- |
| $C_{sub, O}$ | `Organ_substrate_carbon` | mol m⁻² |
| $C_{str, O}$ | `Organ_structural_carbon` | mol m⁻² |
| $M_O$ | `Organ` | Mg ha⁻¹ |
| $v_{\max, O}$ | `Organ_utilization_rate_constant` | hr⁻¹ |
| $K_O$ | `Organ_utilization_km` | dimensionless |
| $k_{res, O}$ | `Organ_respiration_factor` | dimensionless |
| $\sigma_{O_i \to O_j}$ | `substrate_conductance_A_to_B` | hr⁻¹ |
| $\gamma$ | `transportation_gamma_exponent` | dimensionless |
| $v_{sene, \max, O}$ | `Organ_senescence_fraction_max` | hr⁻¹ |
| $\alpha_O$ | `Organ_senescence_alpha` | DVI⁻¹ |
| $\beta_O$ | `Organ_senescence_beta` | DVI |
| $f_r$ | `Organ_senescence_reuse_factor` | dimensionless |
| $f$ | `Organ_carbon_to_mass_factor` | Mg ha⁻¹ / (mol m⁻²) |
| $DVI_{pod\ start}$ | `Pod_start_dvi` | DVI |
| $DVI_{stop\ growth}$ | `stop_growth_dvi` | DVI |
| $A_{net}$ | `canopy_assimilation_rate` | Mg ha⁻¹ hr⁻¹ |
| $r_{u, O}$ | `Organ_utilization_rate` | mol m⁻² hr⁻¹ |
| $r_{trans, O_i \to O_j}$ | `substrate_transport_A_to_B` | mol m⁻² hr⁻¹ |

The Hill coefficient $h = 2$ is a constant in the code
(`thornley_nutrient_dynamics::hill_coefficient`).

### Numerical safeguards

Because the model runs at an hourly time step, the code includes several checks
that are not part of the equations above:

- The utilization rate cannot exceed the organ's substrate carbon. Utilization
  and senescence are zero when the substrate carbon is not positive, for the pod
  before $DVI_{pod\ start}$, and for all organs after $DVI_{stop\ growth}$.
- The transport gradient is calculated from the substrate carbon remaining after
  the current hour's utilization, and the transport rate cannot exceed the
  remaining substrate carbon of the source organ.
- A negative leaf assimilation rate (net respiration) cannot remove more than
  the leaf substrate carbon.
- $A_{net}$ is converted from Mg ha⁻¹ hr⁻¹ (as glucose) to mol C m⁻²
  hr⁻¹ before it is added to the leaf substrate carbon.

## References

- [Lochocki, E. B. et al.][Lochocki 2022] (2022) "BioCro II: a software package
  for modular crop growth simulations." _in silico Plants_ **4**: diac003.

- [Matschinsky, F. M.][Matschinsky 1996] (1996) "A Lesson in Metabolic
  Regulation Inspired by the Glucokinase Glucose Sensor Paradigm." _Diabetes_
  **45**: 223–241.

- [Matthews, M. L. et al.][Matthews 2022] (2022) "Soybean-BioCro: a
  semi-mechanistic model of soybean growth." _in silico Plants_ **4**: diab032.

- [Thornley, J. H. M.][Thornley 1972] (1972) "A Model to Describe the
  Partitioning of Photosynthate during Vegetative Plant Growth." _Ann Bot_
  **36**: 419–430.

- [Thornley, J. H. M.][Thornley 1998] (1998) "Modelling Shoot:Root Relations:
  the Only Way Forward?" _Ann Bot_ **81**: 165-171.

- [Thornley, J. H. M][Thornley 2011] (2011) "Plant growth and respiration
  re-visited: maintenance respiration defined – it is an emergent property of,
  not a separate process within, the system – and why the
  respiration: photosynthesis ratio is conservative." _Ann Bot_ **108**:
  1365–1380.

- Ureta, T. (1976) "The allosteric regulation of hexokinase C from amphibian
  liver." _J Biol Chem_ **251**: 5035–5042.

- [Van Schaftingen, E.][Van Schaftingen 2013] (2013) "Hexokinase/Glucokinase."
  In _Encyclopedia of Biological Chemistry (Second Edition)_, 543–547.

[Lochocki 2022]:https://doi.org/10.1093/insilicoplants/diac003
[Matschinsky 1996]:https://doi.org/10.2337/diab.45.2.223
[Matthews 2022]:https://doi.org/10.1093/insilicoplants/diab032
[Thornley 1972]:https://doi.org/10.1093/oxfordjournals.aob.a084601
[Thornley 1998]:https://doi.org/10.1006/anbo.1997.0529
[Thornley 2011]:https://doi.org/10.1093/aob/mcr238
[Van Schaftingen 2013]:https://doi.org/10.1016/B978-0-12-378630-2.00073-6
