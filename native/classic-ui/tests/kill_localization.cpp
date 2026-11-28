#include "../../../src/tron/gLightStats.h"

#include <iostream>

namespace {
using lightstats::Name;
using lightstats::Notice;

int failures = 0;

void expect(bool passed, const char* scenario) {
    if (!passed) {
        std::cerr << "FAIL: " << scenario << '\n';
        ++failures;
    }
}
}

int main() {
    const std::vector<Name> names = {{1, " Hunter\tOne "}, {2, "Prey"}, {3, "Spectator"}};
    struct Example {
        const char* message;
        const char* scenario;
        Notice expected;
    };
    const Example examples[] = {
        {"Hunter  One a vaincu Prey et gagne 5 points.", "French scored frag", {1, 2, false, 5}},
        {"Hunter One liess Prey f\374r 2 Punkte in die Falle laufen.", "German Latin-1 scored frag", {1, 2, false, 2}},
        {"Hunter One liess Prey f\303\274r 2 Punkte in die Falle laufen.", "German UTF-8 scored frag", {1, 2, false, 2}},
        {"Hunter One provoca el cuelgue de Prey.", "Spanish free frag", {1, 2, false, 0}},
        {"Hunter One zniszczyl Prey dostajac 7 pkt.", "Polish scored frag shared by both variants", {1, 2, false, 7}},
        {"Prey perd 4 points parcequ'il s'est suicide.", "French scored suicide", {2, 2, false, 0}},
        {"Prey popelnil samob\363jstwo.", "Polish Latin-1 free suicide", {2, 2, false, 0}},
        {"Prey popelnil samobojstwo.", "Polish transliterated free suicide", {2, 2, false, 0}},
        {"Hunter One zniszczyl Prey, kt\363ry jest z nim w druzynie! Boo! Za to nie ma punkt\363w!",
            "Polish teamkill", {1, 2, true, 0}},
        {"Hunter One provoca el cuelgue del compa\361ero de equipo Prey! Buu! Ning\372n punto por eso!",
            "Spanish teamkill", {1, 2, true, 0}},
        {"Hunter One core dumped Prey.", "English fallback free frag", {1, 2, false, 0}},
        {"Spectator: Hunter One a vaincu Prey et gagne 5 points.", "spoofed chat", {}},
        {"Hunter One a vaincu Prey et gagne 5 points. hi", "trailing payload", {}},
        {"Hunter One a vaincu Prey et gagne 9999999999999999 points.", "numeric overflow", {}},
        {"Hunter One a vaincu Prey et gagne cinq points.", "non-numeric award", {}},
        {"hunter One a vaincu Prey et gagne 5 points.", "case-sensitive name", {}},
        {"Hunter One a vaincu Pre et gagne 5 points.", "partial victim name", {}},
        {"Hunter One a gagne 5 points.", "unrelated score increase", {}},
    };
    for (const auto& example : examples) {
        const Notice actual = lightstats::parse(example.message, names);
        const Notice& expected = example.expected;
        expect(actual.killer == expected.killer && actual.victim == expected.victim
            && actual.teamkill == expected.teamkill && actual.points == expected.points, example.scenario);
    }

    auto ambiguous = names;
    ambiguous.push_back({4, " Prey "});
    expect(!lightstats::parse("Hunter One zniszczyl Prey.", ambiguous).victim, "ambiguous localized victim");
    ambiguous.back() = {4, "Hunter One"};
    expect(!lightstats::parse("Hunter One a vaincu Prey et gagne 5 points.", ambiguous).victim,
        "ambiguous localized killer");
    ambiguous = {{1, "Hunter"}, {2, "Prey"}, {3, "Prey dostajac 7 pkt"}};
    expect(!lightstats::parse("Hunter zniszczyl Prey dostajac 7 pkt.", ambiguous).victim,
        "ambiguous free and scored frag");
    std::string embeddedNull = "Hunter One a vaincu Prey et gagne 5 points.";
    embeddedNull.append("\0 hi", 4);
    expect(!lightstats::parse(embeddedNull, names).victim, "embedded null does not hide trailing payload");

    lightstats::Ledger ledger;
    auto life = ledger.begin(101, 2);
    const auto frag = lightstats::parse("Hunter One zniszczyl Prey.", names);
    expect(ledger.death(life) && ledger.credit(life, frag.killer, frag.teamkill), "localized frag credits the killer");
    expect(!ledger.credit(life, frag.killer, frag.teamkill), "duplicate localized notice does not credit again");
    life = ledger.begin(102, 2);
    const auto suicide = lightstats::parse("Prey se suicida.", names);
    expect(ledger.death(life) && suicide.killer && !ledger.credit(life, suicide.killer, suicide.teamkill),
        "localized suicide does not credit a kill");
    life = ledger.begin(103, 2);
    const auto teamkill = lightstats::parse("Hunter One hat den Teampartner Prey beseitigt! Buh! Daf\374r gibt es keinen einzigen Punkt!", names);
    expect(ledger.death(life) && teamkill.killer && !ledger.credit(life, teamkill.killer, teamkill.teamkill),
        "localized teamkill does not credit a kill");
    expect(ledger.get(1).kills == 1 && ledger.get(2).kills == 0 && ledger.get(2).deaths == 3,
        "localized eliminations preserve ledger totals");

    if (!failures) std::cout << "Localized elimination notices passed\n";
    return failures == 0 ? 0 : 1;
}
