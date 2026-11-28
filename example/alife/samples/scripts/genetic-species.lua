-- The same logical schema and behavior as genetic-species.js.
-- Lua arrays are one-based, so traits[1] corresponds to JS traits[0].
function canRoam(self)
    return self.energy >= self.threshold + self.traits[1] - self.thrift
end
function canScout(self)
    return canRoam(self) and self.alert
end
lo6rsHost.call('defineSpecies', {'RoamingGrazer', 'Roaming grazer', 'alife::GeneticCreature',
    {{'threshold', 'Movement threshold', 'energy', {25}, {{'units', 'energy'}}},
     {'traits', 'Sensory traits', 'alleles', {}, {}}},
    {{'behavior_family', 'roam'}}, {{'permits_movement', 'canRoam'}}})
lo6rsHost.call('defineSpecies', {'AlertScout', 'Alert scout', 'RoamingGrazer',
    {{'alert', 'Alert', 'flag', {true}, {}}},
    {{'behavior_family', 'scout'}}, {{'permits_movement', 'canScout'}}})
