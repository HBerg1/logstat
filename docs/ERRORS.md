# ERRORS — erreurs rencontrées, à corriger

| # | Étape | Erreur / constat | Cause (si vérifiée) | Statut |
|---|---|---|---|---|
| E1 | B1 | `git push` refusé : « push declined due to email privacy restrictions » (le commit porte l'email personnel). Dépôt créé, privé, vide. | Réglage GitHub « Block command line pushes that expose my email ». Correction proposée : email noreply GitHub en config locale + réécriture des commits locaux (non poussés) ; à valider par l'utilisateur. | à corriger |
| E2 | B2 | TSan : « FATAL: ThreadSanitizer: unexpected memory mapping » au lancement des tests (noyau WSL2 6.18, ASLR trop aléatoire ; `vm.mmap_rnd_bits` non lisible sans droits). | Incompatibilité TSan / ASLR. Contournement appliqué : lanceur `setarch -R` via CROSSCOMPILING_EMULATOR dans tests/CMakeLists.txt (sans sudo). À re-vérifier sur la CI. | contourné, à vérifier en CI |
| E3 | B3 | `clang-tidy -p build/debug` échoue : « unknown argument: -fmodules-ts / -fmodule-mapper » (compile_commands généré avec g++). | Options propres à GCC 14 + CMake. Correction : preset `clang` (clang++-20) dédié au lint ; commande dans CLAUDE.md à mettre à jour. | corrigé (clang-tidy exit 0 avec preset clang) |
