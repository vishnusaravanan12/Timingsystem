// To parse this JSON data, do
//
//     final fetchUserData = fetchUserDataFromJson(jsonString);

import 'dart:convert';

FetchUserData fetchUserDataFromJson(String str) =>
    FetchUserData.fromJson(json.decode(str));

String fetchUserDataToJson(FetchUserData data) => json.encode(data.toJson());

class FetchUserData {
  String status;
  int code;
  String message;
  List<Datum> data;

  FetchUserData({
    required this.status,
    required this.code,
    required this.message,
    required this.data,
  });

  factory FetchUserData.fromJson(Map<String, dynamic> json) => FetchUserData(
    status: json["status"],
    code: json["code"],
    message: json["message"],
    data: List<Datum>.from(json["data"].map((x) => Datum.fromJson(x))),
  );

  Map<String, dynamic> toJson() => {
    "status": status,
    "code": code,
    "message": message,
    "data": List<dynamic>.from(data.map((x) => x.toJson())),
  };
}

class Datum {
  int timerId;
  double startTime; // changed from int → double
  double endTime;
  double durationMs;
  DateTime createdDate;
  dynamic modifiedDate;

  Datum({
    required this.timerId,
    required this.startTime,
    required this.endTime,
    required this.durationMs,
    required this.createdDate,
    required this.modifiedDate,
  });

  factory Datum.fromJson(Map<String, dynamic> json) => Datum(
    timerId: json["timerId"],
    startTime: json["startTime"]?.toDouble(), // toDouble safely
    endTime: json["endTime"]?.toDouble(),
    durationMs: json["durationMS"]?.toDouble(),
    createdDate: DateTime.parse(json["createdDate"]),
    modifiedDate: json["modifiedDate"],
  );

  Map<String, dynamic> toJson() => {
    "timerId": timerId,
    "startTime": startTime,
    "endTime": endTime,
    "durationMS": durationMs,
    "createdDate": createdDate.toIso8601String(),
    "modifiedDate": modifiedDate,
  };
}
