// A megvalósítás a secure_store.h fejlécben van (header-only).
//
// Miért: a Code::Blocks projektbe felvett külön .cpp fájl könnyen kimarad a
// buildből (például ha a projektfájl régi példányát használod), és akkor a
// linker „undefined reference to vp::secureSeal” hibát ad. A header-only
// megoldásnál elég a fejlécet include-olni, nincs mit kifelejteni.
//
// Ez a fájl szándékosan üres: nem kell fordítani, de ha benne van a
// projektben, akkor sem okoz gondot (nincs benne szimbólum).
#include "secure_store.h"
