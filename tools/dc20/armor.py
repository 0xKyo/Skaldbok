"""The book's five rules about Armor, said once: the intro above the cards of the Armor category."""

# the rules of the book it takes the place of (its table of examples is left out: each row of it is a card)
REPLACED = ["Armor", "Armor Type", "Wearing Armor", "Armor Examples", "Customized Armor"]

def _section(name: str, *body: str) -> dict:
    return {"name": name, "body": "\n".join(body)}


def intro() -> dict:
    return {"body": "\n".join([
        "Armor can improve your Defense and give Damage Reduction. Creatures not wearing it are Unarmored.",
        "• Don or doff: 1 minute for Light Armor, 10 minutes for Heavy. You have its benefits while wearing it.",
        "• Without Training in the Armor you wear, you have DisADV on Attack Checks and Spell Checks.",
        "• Some Armor grants Physical or Elemental [[Damage Reduction]] (PDR, EDR).",
    ]), "sections": [
        _section("Light Armor",
                 "Protection worn by most creatures: leather coats, padded jackets, heavy robes. Describe it as you like, but it doesn’t "
                 "count as Metal Armor (for Features, Spells, Weapon effects, etc.) unless stated."),
        _section("Heavy Armor",
                 "Made for traditional warfare, and needs extensive combat training to use best: lamellar, laminar and plate. It all "
                 "counts as Metal Armor unless stated.",
                 "Impactful Unarmed Strikes: your Unarmed Strikes deal +1 damage on Heavy Hits while you wear it."),
        _section("Customized Armor",
                 "At Character Creation (or crafting one later), choose Light or Heavy and give it 2 points of Properties, none more "
                 "than once unless stated. The cost in points is in parentheses.",
                 "Light or Heavy:",
                 "• (1) PD Increase: +1 PD Bonus. Can be taken twice.",
                 "• (1) AD Increase: +1 AD Bonus. Can be taken twice.",
                 "• (2) EDR: Elemental Damage Reduction.",
                 "Heavy only:",
                 "• (2) PDR: Physical Damage Reduction.",
                 "• (-1) Bulky: your Speed is reduced by 1.",
                 "• (-1) Rigid: you have DisADV on Agility Checks."),
    ]}
