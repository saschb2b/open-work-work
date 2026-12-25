- **A script's arrays end at element 32767, as in 1.29.2.** A map that wrote past the end found its value there again
  later. Now nothing is kept there, and the element reads as empty.
