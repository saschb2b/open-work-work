- **Removing Blight clears the four tiles round each corner, as in 1.29.2.** A Farm, Lumber Mill or Town Hall made
  inside Blight, `SetBlight(..., false)` and `SetBlightPoint(..., false)` now leave a 256 by 256 clear hole round
  each corner they take, where a hole only showed once every corner of a tile was gone; the terrain texture still
  follows the corners.
