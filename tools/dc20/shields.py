"""The book's five rules about Shields, said once: the intro of the Shields category. Its sections named like a group of cards ("Light
Shields") show in that group's tab."""

# the rules of the book it takes the place of (its table is left out: each row of it is a card)
REPLACED = ["Shield Type", "Wielding a Shield", "Shield Properties", "Shield Table", "Customized Shields"]


def _section(name: str, *body: str) -> dict:
    return {"name": name, "body": "\n".join(body)}


def intro() -> dict:
    return {"body": "\n".join([
        "A Shield occupies the hand wielding it, and you have its benefits while wielding it.",
        "• Equip or stow: 1 AP.",
        "• Without Training in the Shield you wield, you have DisADV on Attack Checks and Spell Checks.",
        "• With Training, you can make a Melee Martial Attack with it, dealing 1 Bludgeoning damage on a Hit.",
        "• Throwing one without Toss makes it an Improvised Weapon for that Attack (see [[Throwing Melee Weapons|Throwing]]).",
        "• With two Shields, you gain the bonuses of only one (a Minor Action changes which), and you are immune to Flanking.",
    ]), "sections": [
        _section("Light Shields", "Simple and easy to wield, like a Buckler."),
        _section("Heavy Shields", "Designed for warfare, like a Tower Shield."),
        _section("Customized Shields",
                 "At Character Creation (or crafting one later), choose Light or Heavy and give it 2 points of Properties, none more "
                 "than once unless stated. The cost in points is in parentheses.",
                 "Light:",
                 "• (1) PD Increase: +1 PD Bonus.",
                 "• (1) AD Increase: +1 AD Bonus.",
                 "• (1) Grasp: counts as a free hand when Grappling, Reloading a Weapon or Attacking with a Versatile Weapon.",
                 "• (1) Toss: throw it as a Ranged Martial Attack (5/10). Thrown farther, it is an Improvised Weapon.",
                 "Heavy:",
                 "• (1) PD Increase: +1 PD Bonus. Can be taken twice.",
                 "• (1) AD Increase: +1 AD Bonus. Can be taken twice.",
                 "• (1) Mounted: its PD and AD Bonuses also apply to your Mount’s Defenses.",
                 "• (2) PDR: Physical Damage Reduction.",
                 "• (2) EDR: Elemental Damage Reduction.",
                 "• (-1) Bulky: your Speed is reduced by 1.",
                 "• (-1) Rigid: you have DisADV on Agility Checks."),
    ]}
