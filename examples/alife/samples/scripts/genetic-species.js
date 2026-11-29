// Trusted species definition. No native source change is needed for these classes.
// The declaration records use LO6RS's engine-neutral schema vocabulary.
function canRoam(self) {
    return self.energy >= self.threshold + self.traits[0] - self.thrift;
}
function canScout(self) {
    return canRoam(self) && self.alert;
}
lo6rsHost.call('defineSpecies', ['RoamingGrazer', 'Roaming grazer', 'alife::GeneticCreature',
    [['threshold', 'Movement threshold', 'energy', [25], [['units', 'energy']]],
     ['traits', 'Sensory traits', 'alleles', [], []]],
    [['behavior_family', 'roam']], [['permits_movement', 'canRoam']]]);
lo6rsHost.call('defineSpecies', ['AlertScout', 'Alert scout', 'RoamingGrazer',
    [['alert', 'Alert', 'flag', [true], []]],
    [['behavior_family', 'scout']], [['permits_movement', 'canScout']]]);
void 0;
