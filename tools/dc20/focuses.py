"""The book's five rules about Spell Focuses, said once: the intro above the cards of the Spell Focuses category."""

# the rules of the book it takes the place of (its table of examples is left out: each name in it is a card)
REPLACED = ["Spell Focuses", "Spell Focus Properties", "Spell Focus Examples", "Customized Focuses", "Reskinning Spell Focus"]


def _section(name: str, *body: str) -> dict:
    return {"name": name, "body": "\n".join(body)}


def intro() -> dict:
    return {"body": "\n".join([
        "You must hold a Spell Focus in a hand to benefit from its Properties.",
        "• Holding it counts as performing Somatic Components, but you are still noticeably casting a Spell.",
        "• Without Training in the Focus you wield, you don’t benefit from its Properties.",
    ]), "sections": [
        _section("Customized Spell Focus",
                 "At Character Creation (or crafting one later), give it 1 point of Properties, none more than once. If a Property has a "
                 "requirement, the Focus must meet it first."),
        _section("Properties",
                 "The cost in points is in parentheses.",
                 "• (1) Channeling: +1 to Spell Checks.",
                 "• (1) Close Quarters: no DisADV on your Ranged Spell Attacks with enemies in Melee Range.",
                 "• (1) Long-Ranged: Spells with a Range greater than 1 get +5 Spaces of range.",
                 "• (1) Muffled: the Verbal Components of your Spells are heard only within 5 Spaces.",
                 "• (2) Powerful: your Spell Attacks deal +1 damage to all targets.",
                 "• (1) Protective: +1 AD.",
                 "• (1) Reach: Spells with a Range of 1 get +1 Space of range.",
                 "• (1) Reactive: when you are the Challenger in a Spell Duel, or helping them, they have ADV on the Check to stop the Spell.",
                 "• (-1) Two-Handed: needs 2 hands to benefit from its Properties.",
                 "• (1) Vicious: +1 to hit with Spell Attacks.",
                 "• (1) Warded: you have MDR."),
        _section("Reskinning",
                 "With your GM’s approval a Focus can look like anything: its look is just flavor, and similar-looking Focuses needn’t "
                 "work alike. A Wand may have the Warded Property; a Two-Handed Focus may be two Focuses, one in each hand, working "
                 "together.",
                 "DC Tip: such a pair only works while both of your hands hold them."),
    ]}
