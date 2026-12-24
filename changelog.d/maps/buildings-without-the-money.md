- **A computer script that asks for a building it cannot pay is answered as in 1.29.2.** `SetProduce` returns true and the
  worker gets the order, which comes to nothing. Ours returned false, so a script could stop at that step for good.
