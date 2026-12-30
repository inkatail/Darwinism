"""Today's events as the Dashboard's Calendar lists them."""

from datetime import datetime
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path

SCRIPT = Path(__file__).parent.parent / "src/session/bin/darwinism-today-events"
loader = SourceFileLoader("today_events", str(SCRIPT))
today_events = module_from_spec(spec_from_loader("today_events", loader))
loader.exec_module(today_events)

NOW = datetime(2026, 3, 11, 12, 0)  # a Wednesday


def found(*lines):
    text = "BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\n" + "\r\n".join(lines) + "\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n"
    return today_events.todays(today_events.read_events(text), NOW)


def test_later_today_and_over():
    assert found("SUMMARY:Lunch\\, late", "DTSTART:20260311T130000", "DTEND:20260311T140000") == [
        {"title": "Lunch, late", "all_day": False, "start": 780}]
    assert found("SUMMARY:Gone", "DTSTART:20260311T080000", "DTEND:20260311T090000") == []
    assert found("SUMMARY:Tomorrow", "DTSTART:20260312T080000", "DTEND:20260312T090000") == []


def test_all_day_and_folded_line():
    assert found("SUMMARY:A long", "  day", "DTSTART;VALUE=DATE:20260310", "DTEND;VALUE=DATE:20260312") == [
        {"title": "A long day", "all_day": True, "start": 0}]
    assert found("SUMMARY:x", "DTSTART;VALUE=DATE:20260310", "DTEND;VALUE=DATE:20260311") == []


def test_repeats():
    weekly = ("SUMMARY:Class", "DTSTART:20260302T150000", "DTEND:20260302T160000")
    assert found(*weekly, "RRULE:FREQ=WEEKLY;BYDAY=MO,WE")
    assert not found(*weekly, "RRULE:FREQ=WEEKLY;BYDAY=MO,TH")
    assert not found(*weekly, "RRULE:FREQ=WEEKLY;BYDAY=MO,WE;COUNT=3")
    assert not found(*weekly, "RRULE:FREQ=WEEKLY;BYDAY=MO,WE", "EXDATE:20260311T150000")
    assert found("SUMMARY:Rent", "DTSTART;VALUE=DATE:20250111", "RRULE:FREQ=MONTHLY")
    assert found("SUMMARY:Birthday", "DTSTART;VALUE=DATE:19900311", "RRULE:FREQ=YEARLY")
    assert not found("SUMMARY:Ended", "DTSTART;VALUE=DATE:20250111", "RRULE:FREQ=DAILY;UNTIL=20260310")
