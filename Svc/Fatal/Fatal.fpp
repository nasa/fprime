module Svc {

  @ Announces a FATAL event with its ID and serialized arguments
  port FatalEvent(
                   Id: FwEventIdType @< The ID of the FATAL event
                   args: Fw.LogBuffer @< Serialized arguments of the FATAL event
                 )

}
