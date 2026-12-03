#!/usr/bin/env python3
"""Classify a local Sonda BLE JSONL report against an owner supplied policy.

The output contains no raw BLE values or addresses and never asserts a
confirmed vulnerability. Preserve the original report and test notes for
manual validation of any candidate.
"""
import argparse
import json
from pathlib import Path

PROTECTED = {5, 8, 15}


def classify(obs, policy):
    error = obs.get("att_error", 0)
    result = {"device_id": obs.get("device_id", ""), "uuid": obs.get("uuid", ""),
              "source": obs.get("source", ""), "confirmed": False,
              "protected_read": error in PROTECTED}
    if error in PROTECTED:
        result.update(status="observacao", reason="Barreira ATT de autenticação/autorização observada")
    elif not obs.get("read_attempted"):
        result.update(status="observacao", reason="Inventário; nenhuma leitura do valor")
    elif error:
        result.update(status="inconclusivo", reason=f"Leitura falhou com erro ATT 0x{error:02X}")
    elif not obs.get("read_ok"):
        result.update(status="inconclusivo", reason="Sem resposta de leitura concluída")
    elif obs.get("truncated"):
        result.update(status="inconclusivo", reason="Valor incompleto")
    elif not obs.get("value_len"):
        result.update(status="inconclusivo", reason="Valor vazio")
    elif not policy:
        result.update(status="inconclusivo", reason="Valor legível; política e sensibilidade não estabelecidas")
    elif not obs.get("unpaired"):
        result.update(status="inconclusivo", reason="Leitura sem pareamento não comprovada")
    else:
        result.update(status="candidato", reason="Política exige autenticação para dado sensível; leitura sem pareamento observada")
    return result


def analyze(report_path, policy_path=None):
    records = [json.loads(line) for line in Path(report_path).read_text().splitlines() if line.strip()]
    sessions = [r for r in records if r.get("schema") in (1, 2) and r.get("type") == "session"]
    if len(sessions) != 1:
        raise ValueError("Relatório precisa de exatamente uma sessão schema 1 ou 2")
    session = sessions[0]
    schema = session["schema"]
    policy = json.loads(Path(policy_path).read_text()) if policy_path else None
    if policy and policy.get("session_id") != session.get("session_id"):
        policy = None
    observations = []
    for obs in records:
        if (obs.get("type") != "observation" or obs.get("schema") != schema or
                obs.get("session_id") != session.get("session_id")):
            continue
        device_policy = (policy or {}).get("devices", {}).get(obs.get("device_id"), {})
        applicable = (device_policy.get("uuid") == obs.get("uuid") and
                      device_policy.get("sensitive_declared") is True and
                      device_policy.get("auth_required") is True)
        observations.append(classify(obs, applicable))
    return {"schema": schema, "session_id": session.get("session_id"),
            "coverage": session.get("coverage", "unknown"),
            "loss_internal": session.get("malformed", 0) + session.get("dropped", 0),
            "evicted": session.get("evicted", 0),
            "note": "Perda no ar não é mensurável por estes contadores; candidato exige validação manual.",
            "observations": observations}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", help="report.jsonl do Flipper")
    parser.add_argument("--policy", help="JSON local com session_id e devices (não publicar)")
    args = parser.parse_args()
    print(json.dumps(analyze(args.report, args.policy), ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
