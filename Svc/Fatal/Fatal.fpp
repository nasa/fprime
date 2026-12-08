module Svc {

  @ Fatal announce port with FATAL Event ID
  port FatalEvent(
                   Id: FwEventIdType @< The ID of the FATAL event
                 )

  @ Fatal announce port with FATAL Event ID and serialized arguments
  port FatalEventWithArgs(
                           Id: FwEventIdType @< The ID of the FATAL event
                           args: Fw.LogBuffer @< Serialized arguments of the FATAL event
                         )

}
