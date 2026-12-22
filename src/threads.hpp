#pragma once

// Sur Switch, un nouveau fil reste sur le cœur de l'affichage : on le déplace.
// Les applications disposent des cœurs 0 à 2. Sans effet ailleurs.
void useCore(int core);
