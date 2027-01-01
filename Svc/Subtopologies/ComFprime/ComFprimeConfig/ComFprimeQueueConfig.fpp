module ComFprimeConfig {

    @ Whether each comQueue queue drops its oldest message when full (true) or the incoming one (false)
    module QueueDropOldest {
        constant events      = false
        constant tlm         = false
        constant file        = false
    }
}
