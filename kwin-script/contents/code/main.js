// Back gesture: reserves a touch edge on the left and right ([ScreenEdges] TouchTarget in kwinrc)
// so that touches starting there do not reach the app. Recognition, animation, haptics and
// KEY_BACK are done by the plasma-mobile-back-gesture service (like Android's BackPanelController).
function nothing() {}
registerTouchScreenEdge(KWin.ElectricLeft, nothing);
registerTouchScreenEdge(KWin.ElectricRight, nothing);
