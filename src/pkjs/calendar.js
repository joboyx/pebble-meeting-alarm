'use strict';

/*
 * Reads the built-in Calendar plugin's source envelope into plain events.
 * Pure: no Pebble globals. ES5 syntax to match the PebbleKit JS runtime.
 *
 * Each envelope instance carries typed property shapes, for example:
 *   name:      { shortText: { text }, longText: { text } }
 *   starts_at: { shortText: { text: "09:30" }, timestamp: { value: <unix s> } }
 *   ends_at:   { shortText: { text: "10:00" }, timestamp: { value: <unix s> } }
 *   all_day:   { boolean: { value } }
 *   calendar:  { shortText: { text } }   (the name of the event's calendar)
 */

/**
 * Converts one Calendar plugin envelope into events for the planner.
 *
 * @param {{instances: Array<{properties: Object}>}} envelope - The object the
 *   Calendar plugin passes to onData.
 * @returns {Array<{title: string, start: number, end: number, allDay: boolean,
 *   calendar: string}>} Events; start and end are in unix seconds.
 */
function eventsFromEnvelope(envelope) {
  return envelope.instances.map(function (instance) {
    var p = instance.properties;
    return {
      title: p.name.longText.text,
      start: p.starts_at.timestamp.value,
      end: p.ends_at.timestamp.value,
      allDay: p.all_day.boolean.value,
      calendar: p.calendar.shortText.text
    };
  });
}

module.exports = {
  eventsFromEnvelope: eventsFromEnvelope
};
