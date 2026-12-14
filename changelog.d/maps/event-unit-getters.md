- **Event unit getters are empty outside their own events.**
  Map triggers that react to several events and ask which unit was ordered, dying, casting or entering now get no unit
  from the getters of the other events, as in 1.29.2, so they take the branch the map's author meant.
