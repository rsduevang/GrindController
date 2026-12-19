# GrindController

An ESP32 controller for pour-over coffee, designed to fit beneath a **Rancilio Rocky SD doserless grinder**. Weigh the water or the beans first. The display calculates the other quantity from your recipe.

**Project status — planning.** The [milestones](https://github.com/rsduevang/GrindController/milestones) and [issues](https://github.com/rsduevang/GrindController/issues) track the build. There is no flashable firmware, verified enclosure or approved motor interface yet.

## How a brew works

Choose a recipe with the push encoder. The proposed default is **60 g of dry coffee per litre of brew water**. The first prototype uses one scale and asks which ingredient you are weighing. Weight alone cannot tell beans from water.

| Start with | What you weigh | What the display shows |
| --- | ---: | ---: |
| Water | 500 g | 30.0 g coffee |
| Water | 623.5 g | 37.4 g coffee |
| Beans | 37.2 g | 620 g water |

### Water first

1. Tare the empty water vessel. Add water away from the grinder and return the vessel to the scale.
2. Confirm the stable reading to save the coffee target.
3. Swap in the grounds cup and tare it. The saved target stays on screen.
4. Press again to start dosing from the hopper. Press once during a run to stop.

### Beans first

1. Tare a dry cup and add beans. The display updates the amount of water as you weigh.
2. Confirm the reading. Transfer the measured beans to the empty hopper.
3. Use the saved water target to weigh the brew water. Grind the pre-weighed batch separately. Some grounds may stay in the grinder, so the controller should never keep running to recover a missing fraction of a gram.

### Recipe math

For this calculation, 1,000 g of input water counts as one litre. The recipe uses water poured into the brewer, before absorption by the grounds.

- Coffee (g) = water (g) × ratio (g/L) ÷ 1,000
- Water (g) = coffee (g) × 1,000 ÷ ratio (g/L)

Keep full precision until display. Changing the recipe to 65 g/L makes the same 500 g of water call for 32.5 g of coffee.

## Fitting the Rocky SD

[Rancilio’s Home Line catalogue, p. 18](https://www.ranciliogroup.com/app/uploads/2019/09/2022_Rancilio_Homeline_Catalogue_ENG.pdf#page=10) lists **120 × 250 × 350 mm** (width × depth × height) and **7 kg** for the Rocky SD. These are overall dimensions. The foot positions and usable space below the chute must be measured on the actual grinder.

The proposed base supports the grinder on a rigid frame. A separate weighing platform under the chute carries only the cup and its contents. The cup must clear the fork and chute, even when full. Keep the display visible and the encoder accessible from the front.

Start with a full-size cardboard mock-up and the grinder unplugged. Check cup removal, tray access, hopper clearance and cable routing. If the water vessel cannot sit freely on the platform, evaluate a removable or second scale before finalizing the enclosure.

## Prototype hardware

| Part | Purpose |
| --- | --- |
| ESP32-S3 development board | Run the recipe calculator, menu and dosing controls offline |
| Display and EC11 push encoder | Show both quantities, change the recipe and confirm each step |
| Load cell and HX711 | Weigh the vessel and contents. Choose capacity after measuring the heaviest filled vessel |
| LED with series resistor | Represent the motor command during bench tests |

**Weight dosing** uses the net weight of grounds in the cup. Test early shutoff to account for coffee still falling after the motor stops. **Timed dosing** uses a measured grind rate at the chosen setting or a directly selected duration. Recalibrate when beans or grind settings change. A scale fault must stop weight dosing without switching to timed operation.

## Build order

| Milestone | Work | Completion check |
| --- | --- | --- |
| [v0.1 · Recipe calculator](https://github.com/rsduevang/GrindController/milestone/1) | [Measure vessels](https://github.com/rsduevang/GrindController/issues/1) → [mock up the base](https://github.com/rsduevang/GrindController/issues/13). In parallel, [set up PlatformIO](https://github.com/rsduevang/GrindController/issues/2) → [test the maths](https://github.com/rsduevang/GrindController/issues/3). | Both examples pass automated tests and the proposed layout fits. |
| [v0.2 · Working scale and menu](https://github.com/rsduevang/GrindController/milestone/2) | [Calibrate the scale](https://github.com/rsduevang/GrindController/issues/4), [build the menu](https://github.com/rsduevang/GrindController/issues/5) and [combine the workflows](https://github.com/rsduevang/GrindController/issues/6). | Swapping containers preserves the target without starting a grind. |
| [v0.3 · Simulated grinding](https://github.com/rsduevang/GrindController/milestone/3) | [Test stop and fault handling](https://github.com/rsduevang/GrindController/issues/7), [timing](https://github.com/rsduevang/GrindController/issues/8) and [weight cutoff](https://github.com/rsduevang/GrindController/issues/9). | The LED turns off on stop, timeout or a required sensor fault and stays off after reset. |
| [v1.0 · Grinder integration](https://github.com/rsduevang/GrindController/milestone/4) | [Review the Rocky SD interface](https://github.com/rsduevang/GrindController/issues/10), [measure real doses](https://github.com/rsduevang/GrindController/issues/11) and [publish the build guide](https://github.com/rsduevang/GrindController/issues/12). | A repeatable build and measured results are available for the tested machine. |

## Safety boundary

Keep the motor disconnected from the prototype through v0.3. Confirming a measurement must never start the grinder. Require a deliberate start, a runtime limit and no automatic restart after a fault or power loss.

Before powered integration, have a qualified professional review the actual grinder controls, motor switching, independent shutdown, spill protection and enclosure. Preserve factory safeguards and access to the power disconnect.
