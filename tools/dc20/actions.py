"""The book's Actions tab, said once: its eleven rules as three tabs (Actions, Minor Actions, Reactions). Every rule, number and example of
the book is here; what it repeats ("You can spend 1 AP to...", the lists of the headings that follow them) is said once."""

# the rules of the book these take the place of
REPLACED = ["Actions", "Taking an Action", "Types of Actions", "Offensive Actions", "Defensive Actions", "Utility Actions",
            "Skill Based Actions", "Held Actions", "Reactions", "Taking a Reaction", "Types of Reactions"]


def _rules(tab: str, name: str, body: list[str], others: list[tuple[str, list[str]]] = ()) -> list[dict]:
    """The rules of a tab: the general one, then one for each thing of its kind (each is a line of the list at the side)."""
    return [{"name": n, "tab": tab, "page": 43, "body": "\n".join(b)} for n, b in [(name, body), *others]]


# what an Action costs, when it is not 1 AP
COSTS = {"Spell": "1 or more AP", "Hold an Action": "the AP of the declared Action"}


def _actions(actions: list[tuple[str, list[str]]]) -> list[dict]:
    """The Actions tab: a line of the list for each, which starts with what it costs."""
    first, *rest = [(n, [f"Cost: {COSTS.get(n, '1 AP')}", *b]) for n, b in actions]
    return _rules("Actions", *first, rest)


ACTIONS = _actions([
    ("Attack", ["Make 1 Attack Check."]),
    ("Disarm", [
        "Attack Check contested by the target’s Athletics, Acrobatics or Trickery (its choice). The target has ADV if it holds the object "
        "with 2 hands; you have DisADV if it is larger than you. You can’t Disarm a creature 2 Sizes larger than you.",
        "Success: the object falls into an unoccupied space of your choice within 1 Space of the creature.",
    ]),
    ("Grapple", [
        "Needs a free hand, target within 1 Space. Athletics contested by its Acrobatics or Athletics; either of you may have ADV or "
        "DisADV from your relative sizes. Success: the creature is Grappled by you.",
        "• Moving the target: spend your own Movement to move it to any Space adjacent to you, or take it with you as you move, while "
        "Slowed (each Space costs 1 extra Space of movement).",
        "• Multiple grapplers: to move or throw (see [[Throw Creature]]) a target others also Grapple, win a Contested Athletics Check "
        "against all of them. Success: you move or throw it and break their Grapples.",
        "• Escape: the target spends 1 AP and makes Acrobatics or Athletics contested by your Athletics. Success: the Grapple ends.",
        "• Incapacitated: if you become Incapacitated, the Grapple ends.",
        "• Forced movement: if an effect would move the target beyond your reach, you make the Check or Save instead of it (only 1 for "
        "both if it targets you both). Success: neither moves. Failure: the Grapple ends and its targets are moved.",
        "• Falling: if the target falls and you don’t, the Grapple ends unless you can carry its weight, holding it suspended.",
    ]),
    ("Shove", [
        "Target within 1 Space. Athletics contested by its Acrobatics or Athletics. Success: push it 1 Space away, or to its left or "
        "right. Success (each 5): push up to 1 more Space.",
        "Knock Prone: after the result, you can reduce the push by 1 Space to knock it Prone.",
        "DC Tip: shoving a creature into a target follows the Collision rules for hitting the target.",
    ]),
    ("Tackle", [
        "After moving at least 2 Spaces in a straight line, against a creature your Size or smaller. Athletics contested by its "
        "Acrobatics or Athletics. Success: you Grapple it, you both move 1 Space in your direction and fall Prone. Success (each 5): "
        "+1 Space moved.",
    ]),
    ("Disengage", [
        "Opportunity Attacks against you have DisADV until the start of your next turn.",
        "Full Disengage: spend 1 more AP to be Immune to them instead.",
    ]),
    ("Dodge", [
        "The next Attack or Grapple against you before the start of your next turn has DisADV.",
        "Full Dodge: spend 1 more AP to give DisADV to all of them until then.",
    ]),
    ("Hide", [
        "Hide from creatures that can’t see you (Unseen): Stealth against their Passive Awareness. Success: you are Hidden (Unseen and "
        "Unheard) from those you beat, until you make a noise louder than a whisper, Attack, cast a Spell with a Verbal Component, or a "
        "creature finds you with the Search Action.",
        "See [[Hidden Creatures]] for more on hiding.",
        "DC Tip: you can be Hidden from one enemy whose Awareness you beat and not from another whose you didn’t.",
    ]),
    ("Move", [
        "Move up to your Speed in Spaces (default 5). You can split the movement before and after other Actions, and can’t end your turn "
        "in another creature’s Space.",
        "Example: with 4 AP you can Move 1 Space, Attack, move 1 more (2 total), Attack again, then move 2 more (4 total).",
    ]),
    ("Help", [
        "Give another creature a d8 Help Die that lasts until the start of your next turn, declaring whom you help and with which type "
        "of Check. The die only aids that type and is gone once used.",
        "• Attack: declare 1 target; you must be within 1 Space of the attacker or the target. The die can be added to an Attack "
        "against that target.",
        "• Skill or Trade Check: declare the type and describe how you help, using a Skill or Trade (the same or another) in which you "
        "have at least 1 Mastery Level.",
        "Multiple Help Penalty: each further Help Action before the end of your turn drops your die 1 step (d8 > d6 > d4, minimum d4). "
        "Only the Help Action causes this; Help Dice from other sources decay independently.",
        "Example: a Hunter with Mastery in Animal can give a Help Die to a Barbarian’s Athletics Check to wrestle an alligator.",
        "DC Tip: the GM may let a PC contribute with something else, such as a Wizard’s Spell, if it makes sense.",
    ]),
    ("Object", [
        "One object interaction:",
        "• Drink a Potion or give one to another creature.",
        "• Attempt to lock or unlock a Lock.",
        "• Make a Trickery Check to activate or disable a trap or mechanism.",
        "• Transfer an Item to or from another creature (only 1 of you spends the AP).",
        "• Throw an Item to a location you can see up to 5 Spaces away.",
    ]),
    ("Spell", ["Cast a Spell you know, spending its Mana Points (MP) if it requires them."]),
    ("Sustain", [
        "Paid at the start of each of your turns, to Sustain an effect until your next one. You can end it at any time for free. "
        "You can’t Sustain while Dazed, and becoming Dazed ends it.",
        "Outside Combat you can Sustain only 1 effect: starting a second ends the first.",
    ]),
    ("Analyze Creature", [
        "A creature you can see or hear: DC 10 Knowledge Check. Success: a piece of lore. Success (each 5): 1 statistic (PD, AD, "
        "Attacks, Abilities, Resistances, Vulnerabilities, Immunities, etc.).",
        "DC Tip: the Check depends on the creature’s type: Arcana (Constructs, Monstrosities, Oozes), History (Dragons, Giants, "
        "Humanoids), Nature (Beasts, Elementals, Fey, Plants), Occultism (Aberrations, Fiends, Undead), Religion (Celestials). A PC "
        "can ask to use a custom Knowledge Trade instead.",
    ]),
    ("Calm Animal", [
        "A Beast that can see or hear you: Animal contested by its Repeated Charisma Save. Success: it is Taunted by you for 1 minute, "
        "or until you target it with a harmful Attack, Spell or other effect. Success (5): Intimidated instead. Success (10): also "
        "Charmed.",
    ]),
    ("Combat Insight", [
        "A creature you can see or hear: Insight contested by its Trickery or Influence (its choice). Success: its emotional state, and "
        "whether it plans to Attack, cast a Spell or flee on its next turn. Success (5): whom it is likely to target with a harmful "
        "ability. Success (10): which ability.",
        "DC Tip: the player says what a PC plans; the GM says what an NPC plans.",
    ]),
    ("Conceal", [
        "Hide an object on yourself or in nearby foliage, debris or decor: Trickery against the Passive Awareness of creatures that can "
        "see you. Success: it is Hidden from those you beat.",
    ]),
    ("Feint", [
        "A creature within 3 Spaces that can see you: Trickery contested by its Insight. Success: the next Attack against it before "
        "the start of your next turn has ADV and deals +1 damage.",
    ]),
    ("Intimidate", [
        "A creature within 10 Spaces that can see or hear you: Intimidation contested by its Charisma Save. Success: it is Intimidated "
        "by you for 1 Round.",
    ]),
    ("Investigate", [
        "Within 1 Space of you, uncover one of these with an Investigation Check:",
        "• Concealed objects on a creature: contested by its Trickery. Success: you know where each is.",
        "• Secret compartments: against their discovery DC. Success: you find those you beat.",
        "• A mechanism (trap, secret door, device). Success: you learn how it works and how to activate and disable it (if it can be).",
    ]),
    ("Extend Jump", [
        "When you Jump: DC 10 Acrobatics. Failure: +1 Jump Distance. Success: +2. Success (each 5): +1 more.",
        "DC Tip: Long Jump distance is your Jump Distance in Spaces; High Jump is your Jump Distance in feet.",
    ]),
    ("Medicine", ["Touch a creature: DC 10 Medicine. Success: end 1 stack of Bleeding. Success (each 5): end 1 more."]),
    ("Mounted Defense", [
        "Maneuver your mount out of danger: DC 10 Animal. Success: the mount’s PD +2 until the start of your next turn. Success (5): "
        "+2 PD. Success (10): +4 PD.",
    ]),
    ("Pass Through", [
        "Move through the Space of a hostile creature within 1 Size of you: contested Martial Check. Success: you move through it as "
        "Difficult Terrain (Slowed). Success (5): without it counting as Difficult Terrain.",
    ]),
    ("Search", [
        "Locate Hidden creatures and concealed objects in your Line of Sight with an Awareness Check.",
        "• Creatures: against their Stealth. Success: you know where those you beat are until the end of your turn, though you can’t "
        "necessarily see them.",
        "• Objects (traps, secret doors, items): against their discovery DC. Success: you find those you beat.",
        "DC Tip: unobstructed sight reaches the horizon; consider DisADV to detect a creature far away, such as beyond 10 Spaces.",
    ]),
    ("Taunt", [
        "A creature within 10 Spaces that can see or hear you: Influence contested by its Charisma Save. Success: it is Taunted by you "
        "for 1 Round.",
    ]),
    ("Hold an Action", [
        "Wait for the right moment: declare an Action and a Trigger (an observable event, such as “an enemy moves into range”). Neither "
        "can then change.",
        "• Pay its AP when you declare it; this turn’s Multiple Check Penalty applies to its Checks.",
        "• If the Trigger occurs before the start of your next turn, take the Action as a Reaction, spending any other resources (SP, "
        "MP) then. It interrupts the Trigger, resolving before those events do.",
        "• If the Trigger never occurs, the Action is lost and so is the AP.",
        "Example: with 2 AP left you hold a Move and an Attack for “my ally is in melee range of an enemy”. When it happens you move "
        "and attack. If 1 Move can’t get you close enough, the Attack is wasted: its AP can’t become a second Move.",
        "DC Tip: a Trigger can be less specific (“I shoot the next enemy I see”), as long as player and GM agree on the intent.",
    ]),
])

REACTIONS = _rules("Reactions", "How Reactions Work", [
    "Actions you take during another creature’s turn. You can’t take one on your own turn, unless it answers another creature’s "
    "Reaction. The Multiple Check Penalty doesn’t affect them.",
    "• Each lists a Prerequisite (the Feature needed to have it: Martial, Spellcasting or other) and a Trigger (when you can take it).",
    "• Only 1 Reaction per Trigger, but any number of Reactions if you meet their conditions and can pay for them.",
    "• Pay their resources (AP, MP, SP, etc.). Spent AP isn’t regained until the end of your turn, so a Reaction costing 1 AP leaves "
    "you 3 of your 4 on your next turn.",
    "Example: a creature leaving a Martial PC’s reach allows only 1 Opportunity Attack (which can still take AP for Martial "
    "Enhancements).",
    "Example: an Attack within 1 Space of a Martial PC lets them Parry it (1st Trigger); if it still Hits (2nd Trigger), they can use "
    "Protection to share the damage with the target.",
    "DC Tip: a creature that spent all 4 AP before its turn starts it with 0, so the turn ends at once and it gets the 4 back.",
], [
    ("Opportunity Attack", [
        "Prerequisite: Martial Path",
        "Trigger: a creature you can see in your Melee Range moves out of it, draws a Weapon or Spell Focus, picks an item up off the "
        "ground or takes the Object Action.",
        "Reaction: spend 1 AP to make a Melee Martial Attack against it. You can spend more AP to gain ADV or use Maneuvers.",
    ]),
    ("Spell Duel", [
        "Prerequisite: Spellcasting Path",
        "Trigger: you see an MP Effect being cast, with the Caster or a target within 5 Spaces of you.",
        "Reaction: as the Challenger, try to stop it by spending AP equal to the MP Effect’s base AP cost and 1 or more MP (up to your "
        "Mana Spend Limit). If several want to, one is the Challenger and the others assist through Combo Casting; others can also "
        "assist the Caster (see [[Combo Spellcasting]]).",
        "• Contest: your Spell Check against the Spell Check or Spell Attack that casts the effect (if it needs none, the Caster makes "
        "a Spell Check as a Reaction). Each side adds twice the MP it spent.",
        "• Success: the MP Effect fails.",
        "• Failure: it takes effect; the Caster’s MP bonus doesn’t count toward its Success and Failure Statements.",
        "• Tie: it fails, and you each roll on the Wild Magic Surge Table; that effect lasts until 1 Round has passed.",
        "• Whatever the result, both spend their AP, MP and other resources.",
        "Example: the Caster spends 1 AP and 2 MP on a Spell Attack; the Challenger spends 1 AP and at least 1 MP. The Caster’s Attack "
        "Check gets +4 and the Challenger’s Spell Check +2. If the Caster wins, the +4 doesn’t count toward a Heavy Hit or higher.",
        "Beta Note: enemies have no MP costs, so assume their MP Effects cost half their Level (rounded up).",
    ]),
])

MINOR = _rules("Minor Actions", "Minor Actions", [
    "Once per turn you can do up to 2 of these without spending AP, with no other Action (such as an Attack) between the two:",
    "• Open or close a door.",
    "• Grab or release an item.",
    "• Retrieve or stow an item.",
    "• Draw or sheathe a weapon.",
    "To perform a Minor Action again during the same turn, spend 1 AP.",
])

RULES = [*ACTIONS, *MINOR, *REACTIONS]
